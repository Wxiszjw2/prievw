// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#include "videopage.h"

#include "mpvhandle.h"
#include "player.h"
#include "softwarevideo.h"
#include "urls.h"

#include "base/i18n.h"
#include "base/logging.h"
#include "base/strings.h"
#include "ui/application.h"
#include "ui/cell_layout.h"
#include "ui/color_provider.h"
#include "ui/event.h"
#include "ui/icon.h"
#include "ui/label.h"
#include "ui/painter.h"
#include "ui/progress_bar.h"
#include "ui/slider.h"
#include "ui/subsurface.h"
#include "ui/theme.h"
#include "ui/window.h"

#include <mpv/client.h>
#include <mpv/render.h>
#include <mpv/render_gl.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <clocale>
#include <cmath>
#include <condition_variable>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <thread>
#include <unordered_set>

using namespace cutefish;
using cutefish::i18n::tr;
using ui::rounding::centeredStart;
using namespace std::chrono_literals;

namespace fs = std::filesystem;

static const base::LogCategory cfPreviewVideo("miyoru.preview.video", base::LogLevel::Warning);

static constexpr double kMinVideoZoom = 1.0;
static constexpr double kMaxVideoZoom = 6.0;
static constexpr double kPanDragSlop = 6.0;

namespace {

static std::string lowerSuffixOf(const std::string& path)
{
    const std::string name = fs::path(path).filename().string();
    const size_t dot = name.rfind('.');
    if (dot == std::string::npos)
        return {};
    return base::strings::toAsciiLower(name.substr(dot + 1));
}

static bool looksLikeMpegTs(const std::string& path)
{
    std::ifstream in(path, std::ios::binary);
    if (!in)
        return false;
    std::array<unsigned char, 512> buf {};
    in.read(reinterpret_cast<char*>(buf.data()), buf.size());
    const std::streamsize n = in.gcount();
    if (n <= 0)
        return false;
    if (buf[0] == 0x47 && (n < 189 || buf[188] == 0x47))
        return true;
    for (std::streamsize i = 0; i < n; ++i) {
        if (buf[size_t(i)] == 0)
            return true;
    }
    return false;
}

static std::string formatDuration(double seconds)
{
    if (!std::isfinite(seconds) || seconds < 0)
        seconds = 0;
    const int64_t total = int64_t(std::floor(seconds + 0.5));
    const int64_t hours = total / 3600;
    const int64_t mins = (total % 3600) / 60;
    const int64_t secs = total % 60;
    char buf[32];
    if (hours > 0)
        std::snprintf(buf, sizeof(buf), "%lld:%02lld:%02lld", static_cast<long long>(hours),
                      static_cast<long long>(mins), static_cast<long long>(secs));
    else
        std::snprintf(buf, sizeof(buf), "%lld:%02lld", static_cast<long long>(mins),
                      static_cast<long long>(secs));
    return buf;
}

static void* glProcAddress(void*, const char* name)
{
    return ui::Subsurface::getProcAddress(name);
}

// Wayland subsurface backing mpv's OpenGL output below the window.
class VideoOutputSurface
{
public:
    VideoOutputSurface(Player& player, ui::Window* window)
        : m_playerWeak(player.weakPtr())
        , m_handle(player.handle())
        , m_surface(std::make_unique<ui::Subsurface>(window, ui::Subsurface::Stacking::Below))
    {
        if (!m_surface->isValid())
            return;
        m_surface->setOpaque(true);
        m_surface->onResize = [this](base::Size) {
            {
                std::lock_guard lock(m_mutex);
                m_dirty = true;
            }
            m_wake.notify_all();
            m_surface->wakeUp();
        };
        m_selfWeak = m_weakFactory.getWeakPtr();
        m_thread = std::thread([this] { run(); });
    }

    ~VideoOutputSurface()
    {
        stopThread();
        m_surface.reset();
        if (m_contextReady && m_playerWeak)
            m_playerWeak->setRenderLost();
    }

    bool isValid() const { return m_surface && m_surface->isValid(); }

    void setGeometry(const ui::RectF& rect)
    {
        if (m_surface)
            m_surface->setGeometry(rect);
    }

    std::function<void()> onFailed;

private:
    void stopThread()
    {
        if (!m_thread.joinable())
            return;
        {
            std::lock_guard lock(m_mutex);
            m_stopping = true;
        }
        m_wake.notify_all();
        m_surface->wakeUp();
        m_thread.join();
    }

    void fail()
    {
        m_handle->post([weak = m_selfWeak] {
            if (!weak || !weak->onFailed)
                return;
            const std::function<void()> cb = weak->onFailed;
            cb();
        });
    }

    void run()
    {
        if (!m_surface->makeCurrent() || !m_handle->mpv) {
            CF_WARNING(cfPreviewVideo) << "No OpenGL context for video subsurface";
            fail();
            return;
        }
        mpv_opengl_init_params glParams {glProcAddress, nullptr};
        mpv_render_param display {MPV_RENDER_PARAM_INVALID, nullptr};
        if (wl_display* wayland = ui::Subsurface::waylandDisplay())
            display = {MPV_RENDER_PARAM_WL_DISPLAY, wayland};
        mpv_render_param params[] = {
            {MPV_RENDER_PARAM_API_TYPE, const_cast<char*>(MPV_RENDER_API_TYPE_OPENGL)},
            {MPV_RENDER_PARAM_OPENGL_INIT_PARAMS, &glParams},
            display,
            {MPV_RENDER_PARAM_INVALID, nullptr},
        };
        mpv_render_context* context = nullptr;
        if (mpv_render_context_create(&context, m_handle->mpv, params) < 0) {
            m_surface->doneCurrent();
            fail();
            return;
        }
        mpv_render_context_set_update_callback(
                context,
                [](void* data) {
                    auto* self = static_cast<VideoOutputSurface*>(data);
                    {
                        std::lock_guard lock(self->m_mutex);
                        self->m_dirty = true;
                    }
                    self->m_wake.notify_all();
                },
                this);
        m_contextReady = true;
        m_handle->post([player = m_playerWeak] {
            if (player)
                player->setRenderReady();
        });

        for (;;) {
            {
                std::unique_lock lock(m_mutex);
                m_wake.wait(lock, [this] { return m_stopping || m_dirty; });
                if (m_stopping)
                    break;
                m_dirty = false;
            }
            mpv_render_context_update(context);
            const base::Size size = m_surface->beginFrame();
            if (size.width() > 0 && size.height() > 0) {
                mpv_opengl_fbo fbo {0, size.width(), size.height(), 0};
                int flipY = 1;
                int block = 0;
                mpv_render_param render[] = {
                    {MPV_RENDER_PARAM_OPENGL_FBO, &fbo},
                    {MPV_RENDER_PARAM_FLIP_Y, &flipY},
                    {MPV_RENDER_PARAM_BLOCK_FOR_TARGET_TIME, &block},
                    {MPV_RENDER_PARAM_INVALID, nullptr},
                };
                mpv_render_context_render(context, render);
                m_surface->endFrame();
                mpv_render_context_report_swap(context);
                m_surface->waitForFrame(100);
            }
        }
        releaseOutput(context);
        mpv_render_context_free(context);
        m_surface->doneCurrent();
    }

    void releaseOutput(mpv_render_context* context)
    {
        const char* stop[] = {"stop", nullptr};
        if (mpv_command(m_handle->mpv, stop) < 0)
            return;
        const auto deadline = std::chrono::steady_clock::now() + 1s;
        while (std::chrono::steady_clock::now() < deadline) {
            int configured = 0;
            if (mpv_get_property(m_handle->mpv, "vo-configured", MPV_FORMAT_FLAG, &configured) < 0 || !configured)
                return;
            {
                std::unique_lock lock(m_mutex);
                if (!m_wake.wait_for(lock, 5ms, [this] { return m_dirty; }))
                    continue;
                m_dirty = false;
            }
            if (mpv_render_context_update(context) & MPV_RENDER_UPDATE_FRAME) {
                int skip = 1;
                mpv_render_param render[] = {
                    {MPV_RENDER_PARAM_SKIP_RENDERING, &skip},
                    {MPV_RENDER_PARAM_INVALID, nullptr},
                };
                mpv_render_context_render(context, render);
                mpv_render_context_report_swap(context);
            }
        }
    }

    base::WeakPtr<Player> m_playerWeak;
    std::shared_ptr<MpvHandle> m_handle;
    std::unique_ptr<ui::Subsurface> m_surface;
    std::thread m_thread;
    std::mutex m_mutex;
    std::condition_variable m_wake;
    bool m_stopping = false;
    bool m_dirty = true;
    std::atomic<bool> m_contextReady = false;
    base::WeakPtr<VideoOutputSurface> m_selfWeak;
    base::WeakPtrFactory<VideoOutputSurface> m_weakFactory {this};
};

class HudIconButton : public ui::View
{
public:
    HudIconButton(std::string icon, double boxSize, double iconSize)
        : m_boxSize(boxSize)
        , m_iconSize(iconSize)
    {
        setTracksHover(true);
        m_icon = addChild<ui::Icon>(std::move(icon), iconSize);
        m_icon->setColor(ui::Color {255, 255, 255, 255});
    }

    void setIconName(std::string icon)
    {
        m_icon->setIconName(std::move(icon));
        requestPaint();
    }

    bool acceptsPointer() const override { return isEnabled(); }
    std::function<void()> onClicked;

protected:
    void layout() override
    {
        m_icon->setGeometry({centeredStart(geometry().width, m_iconSize),
                             centeredStart(geometry().height, m_iconSize), m_iconSize, m_iconSize});
        m_icon->setColor(ui::Color {255, 255, 255, 255});
        m_icon->setOpacity(isEnabled() ? 1.0 : 0.35);
    }

    void paint(ui::Painter& painter) override
    {
        if (!m_pressed && !m_hovered)
            return;
        const ui::RectF rect = localRect();
        const double alpha = m_pressed ? 0.24 : 0.14;
        painter.fillRoundedRect(rect, rect.height * 0.5, ui::Color {255, 255, 255, 255}.withAlpha(alpha));
    }

    void enabledChanged() override { requestLayout(); requestPaint(); }
    void pointerEnter() override { m_hovered = true; requestPaint(); }
    void pointerLeave() override { m_hovered = false; m_pressed = false; requestPaint(); }
    void pointerPress(const ui::PointerEvent& event) override
    {
        if (event.button == ui::MouseButton::Left) {
            m_pressed = true;
            requestPaint();
        }
    }
    void pointerRelease(const ui::PointerEvent& event) override
    {
        if (!m_pressed)
            return;
        m_pressed = false;
        requestPaint();
        if (localRect().contains(event.position) && isEnabled() && onClicked)
            onClicked();
    }

private:
    double m_boxSize;
    double m_iconSize;
    ui::Icon* m_icon = nullptr;
    bool m_hovered = false;
    bool m_pressed = false;
};

class SpeedChip : public ui::View
{
public:
    SpeedChip()
    {
        setTracksHover(true);
        m_label = addChild<ui::Label>("1.0x");
        m_label->setFontSize(11.0);
        m_label->setWeight(700);
        m_label->setTextAlignment(ui::Label::TextAlignment::Center);
    }

    void setSpeed(double speed)
    {
        char buf[16];
        if (std::abs(speed - std::round(speed)) < 0.05)
            std::snprintf(buf, sizeof(buf), "%.0fx", speed);
        else if (std::abs(speed * 10.0 - std::round(speed * 10.0)) < 0.05)
            std::snprintf(buf, sizeof(buf), "%.1fx", speed);
        else
            std::snprintf(buf, sizeof(buf), "%.2fx", speed);
        m_label->setText(buf);
        requestLayout();
        requestPaint();
    }

    bool acceptsPointer() const override { return true; }
    std::function<void()> onClicked;

protected:
    void layout() override
    {
        m_label->setColor(ui::Color {255, 255, 255, 240});
        const ui::SizeF hint = m_label->sizeHint();
        m_label->setGeometry({4.0, centeredStart(geometry().height, hint.height),
                              std::max(0.0, geometry().width - 8.0), hint.height});
    }

    void paint(ui::Painter& painter) override
    {
        const double alpha = m_pressed ? 0.28 : m_hovered ? 0.18 : 0.11;
        painter.fillRoundedRect(localRect(), geometry().height * 0.5,
                                ui::Color {255, 255, 255, 255}.withAlpha(alpha));
    }

    void pointerEnter() override { m_hovered = true; requestPaint(); }
    void pointerLeave() override { m_hovered = false; m_pressed = false; requestPaint(); }
    void pointerPress(const ui::PointerEvent& event) override
    {
        if (event.button == ui::MouseButton::Left) {
            m_pressed = true;
            requestPaint();
        }
    }
    void pointerRelease(const ui::PointerEvent& event) override
    {
        if (!m_pressed)
            return;
        m_pressed = false;
        requestPaint();
        if (localRect().contains(event.position) && onClicked)
            onClicked();
    }

private:
    ui::Label* m_label = nullptr;
    bool m_hovered = false;
    bool m_pressed = false;
};

} // namespace

// Interactive video surface handling pinch-to-zoom, zoomed drag-panning, tap, and rendering.
class VideoPage::VideoCanvas : public ui::View
{
public:
    explicit VideoCanvas(VideoPage& page)
        : m_page(page)
    {
        setName("videoCanvas");
    }

    ~VideoCanvas() override { detachVideo(); }

    void attach()
    {
        if (m_surface || m_software)
            return;
        const ui::Application* app = ui::Application::instance();
        if (app && app->platform() == ui::Application::Platform::Wayland && window()) {
            auto surface = std::make_unique<VideoOutputSurface>(m_page.player(), window());
            if (surface->isValid()) {
                m_surface = std::move(surface);
                m_surface->onFailed = [this] {
                    m_surface.reset();
                    attachSoftware();
                    if (m_page.onSurfaceChanged)
                        m_page.onSurfaceChanged();
                };
                m_surface->setGeometry(windowRect());
                if (m_page.onSurfaceChanged)
                    m_page.onSurfaceChanged();
                return;
            }
        }
        attachSoftware();
        if (m_page.onSurfaceChanged)
            m_page.onSurfaceChanged();
    }

    void detachVideo()
    {
        const bool hadSurface = m_surface != nullptr;
        if (m_surface)
            m_surface->onFailed = nullptr;
        m_surface.reset();
        m_frames.reset();
        m_software.reset();
        if (hadSurface && m_page.onSurfaceChanged)
            m_page.onSurfaceChanged();
    }

    bool usesSurface() const { return m_surface != nullptr; }

    bool acceptsPointer() const override { return true; }

protected:
    void layout() override
    {
        if (m_surface)
            m_surface->setGeometry(windowRect());
    }

    void paint(ui::Painter& painter) override
    {
        if (m_surface)
            return;
        const ui::RectF rect = localRect();
        if (!m_software || !m_software->hasContext() || !m_page.m_ready) {
            painter.fillRect(rect, ui::Color {0, 0, 0, 255});
            return;
        }
        const int w = std::max(1, int(std::lround(rect.width * painter.scale())));
        const int h = std::max(1, int(std::lround(rect.height * painter.scale())));
        painter.drawImage(m_software->render(w, h), rect);
    }

    void hoverMove(const ui::PointerEvent& event) override
    {
        m_pointer = event.position;
    }

    bool gesture(const ui::GestureEvent& event) override
    {
        if (event.type == ui::GestureEvent::Type::PinchBegin) {
            m_pinchScale = 1.0;
            m_pressed = false;
            return true;
        }
        if (event.type == ui::GestureEvent::Type::PinchUpdate) {
            const double delta = event.scale / std::max(0.01, m_pinchScale);
            m_pinchScale = event.scale;
            m_page.zoomBy(delta, m_pointer);
            if (std::abs(event.delta.x) > 0.01 || std::abs(event.delta.y) > 0.01)
                m_page.panBy(event.delta.x, event.delta.y);
            return true;
        }
        return event.type == ui::GestureEvent::Type::PinchEnd;
    }

    bool scroll(const ui::ScrollEvent& event) override
    {
        if (event.modifiers & ui::ControlModifier) {
            if (event.value120Y != 0)
                m_page.zoomBy(std::pow(1.25, -event.value120Y / 120.0), m_pointer);
            else if (event.deltaY != 0)
                m_page.zoomBy(std::pow(1.006, -event.deltaY), m_pointer);
            return true;
        }
        return false;
    }

    void pointerPress(const ui::PointerEvent& event) override
    {
        if (event.button == ui::MouseButton::Right) {
            if (m_page.onContextMenuRequested)
                m_page.onContextMenuRequested(mapToWindow(event.position));
            return;
        }
        if (event.button != ui::MouseButton::Left)
            return;
        m_pressed = true;
        m_dragged = false;
        m_pressPos = event.position;
        m_lastPos = event.position;
    }

    void pointerMove(const ui::PointerEvent& event) override
    {
        m_pointer = event.position;
        if (!m_pressed)
            return;
        if (!m_dragged && std::hypot(event.position.x - m_pressPos.x, event.position.y - m_pressPos.y) >= kPanDragSlop)
            m_dragged = true;
        if (m_dragged && m_page.m_zoom > kMinVideoZoom + 0.01) {
            m_page.panBy(event.position.x - m_lastPos.x, event.position.y - m_lastPos.y);
            m_lastPos = event.position;
        }
    }

    void pointerRelease(const ui::PointerEvent& event) override
    {
        if (!m_pressed)
            return;
        const bool wasDragged = m_dragged;
        m_pressed = false;
        m_dragged = false;
        if (!wasDragged && localRect().contains(event.position) && m_page.m_ready) {
            if (event.clickCount == 2 && m_page.m_zoom > kMinVideoZoom + 0.02)
                m_page.zoomToFit();
            else
                m_page.togglePlayPause();
        }
    }

private:
    ui::RectF windowRect() const
    {
        const ui::PointF origin = mapToWindow({0, 0});
        return {origin.x, origin.y, geometry().width, geometry().height};
    }

    void attachSoftware()
    {
        if (m_software)
            return;
        m_software = std::make_unique<SoftwareVideo>(m_page.player());
        m_frames = m_software->frameDue.connect([this] { requestPaint(); });
        m_software->ensureContext();
        requestPaint();
    }

    VideoPage& m_page;
    std::unique_ptr<VideoOutputSurface> m_surface;
    std::unique_ptr<SoftwareVideo> m_software;
    base::Subscription m_frames;
    ui::PointF m_pointer;
    double m_pinchScale = 1.0;
    bool m_pressed = false;
    bool m_dragged = false;
    ui::PointF m_pressPos;
    ui::PointF m_lastPos;
};

class VideoPage::VideoHud : public ui::View
{
public:
    explicit VideoHud(VideoPage& page)
        : m_page(page)
    {
        m_play = addChild<HudIconButton>("pause", 32, 18);
        m_play->setName("videoPlayButton");
        m_play->onClicked = [this] { m_page.togglePlayPause(); };

        m_skipBack = addChild<HudIconButton>("skip-back", 28, 16);
        m_skipBack->onClicked = [this] { m_page.seekBy(-10); };

        m_skipForward = addChild<HudIconButton>("skip-forward", 28, 16);
        m_skipForward->onClicked = [this] { m_page.seekBy(10); };

        m_elapsed = addChild<ui::Label>("0:00");
        m_elapsed->setFontSize(11.0);
        m_elapsed->setWeight(600);

        m_seek = addChild<ui::Slider>();
        m_seek->setRange(0, 1);
        m_seek->onMoved = [this](double value) {
            if (m_page.player().seekable())
                m_page.player().seek(value, false);
        };
        m_seek->onPressedChanged = [this] {
            m_seeking = m_seek->isPressed();
            if (!m_seeking)
                update();
        };

        m_total = addChild<ui::Label>("0:00");
        m_total->setFontSize(11.0);
        m_total->setWeight(600);

        m_mute = addChild<HudIconButton>("volume-high", 28, 16);
        m_mute->onClicked = [this] { m_page.toggleMute(); };

        m_speed = addChild<SpeedChip>();
        m_speed->onClicked = [this] { m_page.cycleSpeed(); };
    }

    void update()
    {
        const Player& p = m_page.player();
        m_play->setIconName(p.endReached() ? "replay" : p.paused() ? "play" : "pause");
        m_skipBack->setEnabled(p.seekable());
        m_skipForward->setEnabled(p.seekable());

        const double dur = std::max(0.0, p.duration());
        const double pos = std::clamp(p.position(), 0.0, std::max(dur, 0.0));
        m_seek->setEnabled(p.seekable() && dur > 0);
        m_seek->setRange(0.0, dur > 0 ? dur : 1.0);
        if (!m_seeking)
            m_seek->setValue(pos);

        m_elapsed->setText(formatDuration(pos));
        m_total->setText(formatDuration(dur));

        if (p.muted() || p.volume() == 0)
            m_mute->setIconName("volume-muted");
        else if (p.volume() < 45)
            m_mute->setIconName("volume-low");
        else
            m_mute->setIconName("volume-high");

        m_speed->setSpeed(p.speed());
        requestLayout();
        requestPaint();
    }

    bool acceptsPointer() const override { return true; }

protected:
    void layout() override
    {
        const ui::RectF rect = localRect();
        const double w = rect.width;
        const double h = rect.height;
        const bool compact = w < 360.0;
        const bool tiny = w < 260.0;

        m_skipBack->setVisible(!compact);
        m_skipForward->setVisible(!compact);
        m_mute->setVisible(!tiny);
        m_speed->setVisible(!tiny);
        m_elapsed->setVisible(!tiny);
        m_total->setVisible(!tiny);

        double x = 8.0;
        m_play->setGeometry({x, centeredStart(h, 30.0), 30.0, 30.0});
        x += 32.0;

        if (m_skipBack->isVisible()) {
            m_skipBack->setGeometry({x, centeredStart(h, 28.0), 28.0, 28.0});
            x += 28.0;
        }
        if (m_skipForward->isVisible()) {
            m_skipForward->setGeometry({x, centeredStart(h, 28.0), 28.0, 28.0});
            x += 32.0;
        }

        double right = w - 8.0;
        if (m_speed->isVisible()) {
            const double sw = 38.0;
            right -= sw;
            m_speed->setGeometry({right, centeredStart(h, 24.0), sw, 24.0});
            right -= 4.0;
        }
        if (m_mute->isVisible()) {
            right -= 28.0;
            m_mute->setGeometry({right, centeredStart(h, 28.0), 28.0, 28.0});
            right -= 6.0;
        }

        if (m_elapsed->isVisible()) {
            m_elapsed->setColor(ui::Color {255, 255, 255, 215});
            const ui::SizeF eh = m_elapsed->sizeHint();
            const double ew = std::ceil(eh.width);
            m_elapsed->setGeometry({x + 2.0, centeredStart(h, eh.height), ew, eh.height});
            x += ew + 10.0;
        }
        if (m_total->isVisible()) {
            m_total->setColor(ui::Color {255, 255, 255, 195});
            const ui::SizeF th = m_total->sizeHint();
            const double tw = std::ceil(th.width);
            right -= tw + 2.0;
            m_total->setGeometry({right, centeredStart(h, th.height), tw, th.height});
            right -= 10.0;
        }

        const double sliderW = std::max(36.0, right - x);
        m_seek->setGeometry({x, centeredStart(h, 24.0), sliderW, 24.0});
    }

    void paint(ui::Painter& painter) override
    {
        const ui::RectF rect = localRect();
        const double radius = rect.height * 0.5;
        painter.drawShadow(rect, radius, 8.0, ui::Color {0, 0, 0, 140}, {0, 2});
        painter.drawRoundedRect(rect, {radius, 0, ui::Corners::Circular},
                                ui::Color {20, 22, 26, 220}, 1.0, ui::Color {255, 255, 255, 36});
    }

private:
    VideoPage& m_page;
    HudIconButton* m_play = nullptr;
    HudIconButton* m_skipBack = nullptr;
    HudIconButton* m_skipForward = nullptr;
    ui::Label* m_elapsed = nullptr;
    ui::Slider* m_seek = nullptr;
    ui::Label* m_total = nullptr;
    HudIconButton* m_mute = nullptr;
    SpeedChip* m_speed = nullptr;
    bool m_seeking = false;
};

class VideoPage::ZoomBadge : public ui::View
{
public:
    explicit ZoomBadge(VideoPage& page)
        : m_page(page)
    {
        setTracksHover(true);
        m_label = addChild<ui::Label>("1.0x");
        m_label->setFontSize(11.0);
        m_label->setWeight(700);
        m_label->setTextAlignment(ui::Label::TextAlignment::Center);
    }

    void setZoom(double zoom)
    {
        char buf[16];
        std::snprintf(buf, sizeof(buf), "%.1fx", zoom);
        m_label->setText(buf);
        setVisible(zoom > kMinVideoZoom + 0.02);
        requestLayout();
        requestPaint();
    }

    bool acceptsPointer() const override { return isVisible(); }

protected:
    void layout() override
    {
        m_label->setColor(ui::Color {255, 255, 255, 245});
        const ui::SizeF hint = m_label->sizeHint();
        m_label->setGeometry({8.0, centeredStart(geometry().height, hint.height),
                              std::max(0.0, geometry().width - 16.0), hint.height});
    }

    void paint(ui::Painter& painter) override
    {
        const ui::Color bg = ui::Color {20, 22, 26, uint8_t(m_hovered ? 235 : 205)};
        painter.drawRoundedRect(localRect(), {12.0, 0, ui::Corners::Circular}, bg, 1.0,
                                ui::Color {255, 255, 255, 42});
    }

    void pointerEnter() override { m_hovered = true; requestPaint(); }
    void pointerLeave() override { m_hovered = false; m_pressed = false; requestPaint(); }
    void pointerPress(const ui::PointerEvent& event) override
    {
        if (event.button == ui::MouseButton::Left)
            m_pressed = true;
    }
    void pointerRelease(const ui::PointerEvent& event) override
    {
        if (!m_pressed)
            return;
        m_pressed = false;
        if (localRect().contains(event.position))
            m_page.zoomToFit();
    }

private:
    VideoPage& m_page;
    ui::Label* m_label = nullptr;
    bool m_hovered = false;
    bool m_pressed = false;
};

// --- VideoPage ---

VideoPage::VideoPage()
    : m_player(std::make_unique<Player>())
{
    m_canvas = addChild<VideoCanvas>(*this);
    m_hud = addChild<VideoHud>(*this);
    m_zoomBadge = addChild<ZoomBadge>(*this);
    m_zoomBadge->setVisible(false);
    m_busy = addChild<ui::BusyIndicator>();
    m_busy->setVisible(false);

    m_errorTitle = addChild<ui::Label>();
    m_errorTitle->setFontSize(15.0);
    m_errorTitle->setWeight(700);
    m_errorTitle->setTextAlignment(ui::Label::TextAlignment::Center);
    m_errorTitle->setVisible(false);

    m_errorDetail = addChild<ui::Label>();
    m_errorDetail->setFontSize(12.5);
    m_errorDetail->setTextAlignment(ui::Label::TextAlignment::Center);
    m_errorDetail->setWrap(true);
    m_errorDetail->setVisible(false);

    m_connections.push_back(m_player->changed.connect([this](Player::Property p) { onPlayerChanged(int(p)); }));
    m_connections.push_back(m_player->renderWanted.connect([this] { m_canvas->attach(); }));
    m_connections.push_back(m_player->fileLoaded.connect([this] { onFileLoaded(); }));
    m_connections.push_back(m_player->playbackFailed.connect([this](const std::string& msg) { onPlaybackFailed(msg); }));

    retranslate();
}

VideoPage::~VideoPage()
{
    m_connections.clear();
    if (m_canvas)
        m_canvas->detachVideo();
    m_player.reset();
}

bool VideoPage::isVideoFile(const std::string& path)
{
    if (path.empty())
        return false;
    const std::string ext = lowerSuffixOf(path);
    if (ext.empty())
        return false;
    if (ext == "ts")
        return looksLikeMpegTs(path);
    static const std::unordered_set<std::string> kExts = {
        "3g2", "3gp", "asf", "avi", "divx", "dv", "f4v", "flv",
        "m2ts", "m4v", "mkv", "mov", "mp4", "mpeg", "mpg", "mts",
        "mxf", "ogm", "ogv", "rm", "rmvb", "vob", "webm", "wmv",
    };
    return kExts.contains(ext);
}

std::vector<std::string> VideoPage::supportedPatterns()
{
    return {"*.mp4", "*.mkv", "*.webm", "*.mov", "*.avi", "*.m4v",
            "*.flv", "*.mpeg", "*.mpg", "*.wmv", "*.3gp", "*.ogv", "*.ts"};
}

std::vector<std::string> VideoPage::supportedMimeTypes()
{
    return {"video/mp4", "video/x-matroska", "video/webm", "video/quicktime",
            "video/x-msvideo", "video/x-flv", "video/mpeg", "video/ogg",
            "video/x-ms-wmv", "video/3gpp", "video/mp2t"};
}

ui::RasterImage VideoPage::extractThumbnail(const std::string& path)
{
    if (path.empty() || !fs::exists(path))
        return {};
    std::setlocale(LC_NUMERIC, "C");
    mpv_handle* mpv = mpv_create();
    if (!mpv)
        return {};

    auto cleanup = [&](mpv_render_context* ctx) {
        if (ctx)
            mpv_render_context_free(ctx);
        mpv_terminate_destroy(mpv);
    };

    mpv_set_option_string(mpv, "vo", "libmpv");
    mpv_set_option_string(mpv, "ao", "null");
    mpv_set_option_string(mpv, "aid", "no");
    mpv_set_option_string(mpv, "sid", "no");
    mpv_set_option_string(mpv, "hwdec", "no");
    mpv_set_option_string(mpv, "pause", "yes");
    mpv_set_option_string(mpv, "keep-open", "yes");
    mpv_set_option_string(mpv, "osd-level", "0");
    mpv_set_option_string(mpv, "load-scripts", "no");
    mpv_set_option_string(mpv, "ytdl", "no");
    if (mpv_initialize(mpv) < 0) {
        cleanup(nullptr);
        return {};
    }

    mpv_render_param createParams[] = {
        {MPV_RENDER_PARAM_API_TYPE, const_cast<char*>(MPV_RENDER_API_TYPE_SW)},
        {MPV_RENDER_PARAM_INVALID, nullptr},
    };
    mpv_render_context* ctx = nullptr;
    if (mpv_render_context_create(&ctx, mpv, createParams) < 0) {
        cleanup(nullptr);
        return {};
    }

    const std::string url = urls::fromLocalFile(path);
    const char* load[] = {"loadfile", url.c_str(), nullptr};
    if (mpv_command(mpv, load) < 0) {
        cleanup(ctx);
        return {};
    }

    bool loaded = false;
    const auto loadDeadline = std::chrono::steady_clock::now() + 900ms;
    while (std::chrono::steady_clock::now() < loadDeadline) {
        const mpv_event* ev = mpv_wait_event(mpv, 0.04);
        if (!ev || ev->event_id == MPV_EVENT_NONE)
            continue;
        if (ev->event_id == MPV_EVENT_FILE_LOADED || ev->event_id == MPV_EVENT_VIDEO_RECONFIG) {
            loaded = true;
            break;
        }
        if (ev->event_id == MPV_EVENT_END_FILE || ev->event_id == MPV_EVENT_SHUTDOWN)
            break;
    }
    if (!loaded) {
        cleanup(ctx);
        return {};
    }

    const int width = 220;
    const int height = 140;
    std::vector<uint32_t> pixels(size_t(width) * size_t(height), 0xff000000u);
    int size[2] = {width, height};
    size_t stride = size_t(width) * 4;
    mpv_render_param renderParams[] = {
        {MPV_RENDER_PARAM_SW_SIZE, size},
        {MPV_RENDER_PARAM_SW_FORMAT, const_cast<char*>("bgr0")},
        {MPV_RENDER_PARAM_SW_STRIDE, &stride},
        {MPV_RENDER_PARAM_SW_POINTER, pixels.data()},
        {MPV_RENDER_PARAM_INVALID, nullptr},
    };

    bool drawn = false;
    const auto renderDeadline = std::chrono::steady_clock::now() + 500ms;
    while (std::chrono::steady_clock::now() < renderDeadline) {
        mpv_wait_event(mpv, 0.015);
        mpv_render_context_update(ctx);
        if (mpv_render_context_render(ctx, renderParams) >= 0) {
            // Check whether libmpv produced non-zero pixel data yet.
            for (size_t i = 0; i < pixels.size(); i += 17) {
                if ((pixels[i] & 0x00ffffffu) != 0) {
                    drawn = true;
                    break;
                }
            }
            if (drawn)
                break;
        }
    }

    for (uint32_t& px : pixels)
        px |= 0xff000000u;

    cleanup(ctx);
    return drawn ? ui::RasterImage(width, height, std::move(pixels), true) : ui::RasterImage {};
}

void VideoPage::load(const std::string& path)
{
    m_path = path;
    m_ready = false;
    m_failed = false;
    m_errorMessage.clear();
    m_zoom = kMinVideoZoom;
    m_panX = 0.0;
    m_panY = 0.0;
    m_zoomBadge->setZoom(m_zoom);
    m_errorTitle->setVisible(false);
    m_errorDetail->setVisible(false);
    m_busy->setVisible(true);
    m_busy->setRunning(true);

    m_player->setLoopFile(true);
    m_player->load(urls::fromLocalFile(path), {}, false);
    if (m_player->handle()->mpv)
        m_canvas->attach();
    applyTransform();
    updateHud();
    requestLayout();
    requestPaint();
}

void VideoPage::clear()
{
    m_path.clear();
    m_ready = false;
    m_failed = false;
    m_errorMessage.clear();
    m_zoom = kMinVideoZoom;
    m_panX = 0.0;
    m_panY = 0.0;
    m_zoomBadge->setZoom(m_zoom);
    m_busy->setRunning(false);
    m_busy->setVisible(false);
    m_errorTitle->setVisible(false);
    m_errorDetail->setVisible(false);
    m_player->stop();
    m_canvas->detachVideo();
    requestPaint();
}

bool VideoPage::usesSurface() const
{
    return m_canvas && m_canvas->usesSurface() && !m_failed && !m_path.empty();
}

ui::PointF VideoPage::center() const
{
    const ui::RectF rect = localRect();
    return {rect.width * 0.5, rect.height * 0.5};
}

ui::SizeF VideoPage::fittedVideoSize() const
{
    const double vw = std::max(0.0, geometry().width);
    const double vh = std::max(0.0, geometry().height);
    const Player::Size ps = m_player->videoSize();
    if (ps.isEmpty() || vw <= 0 || vh <= 0)
        return {std::max(1.0, vw), std::max(1.0, vh)};
    const double scale = std::min(vw / double(ps.width), vh / double(ps.height));
    return {std::max(1.0, ps.width * scale), std::max(1.0, ps.height * scale)};
}

void VideoPage::clampPan()
{
    const ui::SizeF fit = fittedVideoSize();
    const double sw = fit.width * m_zoom;
    const double sh = fit.height * m_zoom;
    const double vw = geometry().width;
    const double vh = geometry().height;
    const double maxX = sw > vw ? (sw - vw) / (2.0 * sw) : 0.0;
    const double maxY = sh > vh ? (sh - vh) / (2.0 * sh) : 0.0;
    m_panX = std::clamp(m_panX, -maxX, maxX);
    m_panY = std::clamp(m_panY, -maxY, maxY);
}

void VideoPage::applyTransform()
{
    const std::shared_ptr<MpvHandle> handle = m_player->handle();
    if (!handle || !handle->mpv)
        return;
    double logZoom = std::log2(std::clamp(m_zoom, kMinVideoZoom, kMaxVideoZoom));
    double px = m_panX;
    double py = m_panY;
    mpv_set_property_async(handle->mpv, 0, "video-zoom", MPV_FORMAT_DOUBLE, &logZoom);
    mpv_set_property_async(handle->mpv, 0, "video-pan-x", MPV_FORMAT_DOUBLE, &px);
    mpv_set_property_async(handle->mpv, 0, "video-pan-y", MPV_FORMAT_DOUBLE, &py);
}

void VideoPage::zoomTo(double targetZoom, ui::PointF anchor)
{
    const double next = std::clamp(targetZoom, kMinVideoZoom, kMaxVideoZoom);
    const double oldZoom = m_zoom;
    if (std::abs(next - oldZoom) < 1e-4)
        return;
    const ui::SizeF fit = fittedVideoSize();
    const double oldW = fit.width * oldZoom;
    const double oldH = fit.height * oldZoom;
    const double newW = fit.width * next;
    const double newH = fit.height * next;
    const double cx = geometry().width * 0.5;
    const double cy = geometry().height * 0.5;
    if (oldW > 0 && newW > 0) {
        const double u = (anchor.x - cx) / oldW - m_panX;
        m_panX = (anchor.x - cx) / newW - u;
    }
    if (oldH > 0 && newH > 0) {
        const double v = (anchor.y - cy) / oldH - m_panY;
        m_panY = (anchor.y - cy) / newH - v;
    }
    m_zoom = next;
    clampPan();
    applyTransform();
    m_zoomBadge->setZoom(m_zoom);
    requestLayout();
    if (onStateChanged)
        onStateChanged();
}

void VideoPage::zoomBy(double factor, ui::PointF anchor)
{
    zoomTo(m_zoom * factor, anchor);
}

void VideoPage::zoomToFit()
{
    m_zoom = kMinVideoZoom;
    m_panX = 0.0;
    m_panY = 0.0;
    applyTransform();
    m_zoomBadge->setZoom(m_zoom);
    requestLayout();
    if (onStateChanged)
        onStateChanged();
}

void VideoPage::panBy(double dx, double dy)
{
    if (m_zoom <= kMinVideoZoom + 0.01)
        return;
    const ui::SizeF fit = fittedVideoSize();
    const double sw = fit.width * m_zoom;
    const double sh = fit.height * m_zoom;
    if (sw > 0)
        m_panX += dx / sw;
    if (sh > 0)
        m_panY += dy / sh;
    clampPan();
    applyTransform();
}

void VideoPage::togglePlayPause()
{
    m_player->setPaused(!m_player->paused());
}

void VideoPage::seekBy(double seconds)
{
    if (m_player->seekable())
        m_player->seekRelative(seconds);
}

void VideoPage::toggleMute()
{
    m_player->setMuted(!m_player->muted());
}

void VideoPage::setVolume(int volume)
{
    m_player->setVolume(volume);
}

void VideoPage::stepVolume(int delta)
{
    setVolume(std::clamp(m_player->volume() + delta, 0, 150));
}

void VideoPage::cycleSpeed()
{
    static constexpr std::array<double, 5> kSpeeds = {1.0, 1.25, 1.5, 2.0, 0.75};
    const double cur = m_player->speed();
    size_t nextIdx = 0;
    for (size_t i = 0; i < kSpeeds.size(); ++i) {
        if (std::abs(cur - kSpeeds[i]) < 0.08) {
            nextIdx = (i + 1) % kSpeeds.size();
            break;
        }
    }
    m_player->setSpeed(kSpeeds[nextIdx]);
}

void VideoPage::setTopInset(double inset)
{
    if (m_topInset == inset)
        return;
    m_topInset = inset;
    requestLayout();
}

void VideoPage::setBottomInset(double inset)
{
    if (m_bottomInset == inset)
        return;
    m_bottomInset = inset;
    requestLayout();
}

void VideoPage::setControlsVisible(bool visible)
{
    if (m_controlsVisible == visible)
        return;
    m_controlsVisible = visible;
    requestLayout();
}

void VideoPage::retranslate()
{
    m_errorTitle->setText(tr("Could not play video"));
    requestLayout();
}

void VideoPage::onPlayerChanged(int property)
{
    const auto p = static_cast<Player::Property>(property);
    if (p == Player::Property::Position || p == Player::Property::Duration || p == Player::Property::Paused
        || p == Player::Property::Muted || p == Player::Property::Volume || p == Player::Property::Speed
        || p == Player::Property::Seekable || p == Player::Property::EndReached
        || p == Player::Property::Loaded || p == Player::Property::VideoActive) {
        if (m_player->loaded() && !m_path.empty() && !m_ready) {
            m_ready = true;
            m_busy->setRunning(false);
            m_busy->setVisible(false);
            if (onStateChanged)
                onStateChanged();
        }
        updateHud();
    }
}

void VideoPage::onFileLoaded()
{
    m_ready = true;
    m_failed = false;
    m_busy->setRunning(false);
    m_busy->setVisible(false);
    m_errorTitle->setVisible(false);
    m_errorDetail->setVisible(false);
    applyTransform();
    updateHud();
    requestLayout();
    if (onSurfaceChanged)
        onSurfaceChanged();
    if (onStateChanged)
        onStateChanged();
}

void VideoPage::onPlaybackFailed(const std::string& message)
{
    m_ready = false;
    m_failed = true;
    m_errorMessage = message;
    m_busy->setRunning(false);
    m_busy->setVisible(false);
    m_errorTitle->setVisible(true);
    m_errorDetail->setText(message);
    m_errorDetail->setVisible(!message.empty());
    if (onSurfaceChanged)
        onSurfaceChanged();
    if (onStateChanged)
        onStateChanged();
    requestLayout();
    requestPaint();
}

void VideoPage::updateHud()
{
    if (m_hud)
        m_hud->update();
}

void VideoPage::layout()
{
    const ui::RectF rect = localRect();
    m_canvas->setGeometry(rect);

    const double busySize = 36.0;
    m_busy->setGeometry({centeredStart(rect.width, busySize), centeredStart(rect.height, busySize),
                         busySize, busySize});

    const double hudH = rect.height < 230.0 ? 36.0 : 44.0;
    const double hudW = std::max(140.0, std::min(520.0, rect.width - 24.0));
    const double hudY = std::max(m_topInset + 8.0, rect.height - m_bottomInset - hudH - 8.0);
    m_hud->setVisible(!m_failed && !m_path.empty() && m_controlsVisible && rect.height >= hudH + 40.0);
    m_hud->setGeometry({centeredStart(rect.width, hudW), hudY, hudW, hudH});

    const double badgeW = 48.0;
    const double badgeH = 24.0;
    m_zoomBadge->setGeometry({rect.width - badgeW - 12.0, m_topInset + 10.0, badgeW, badgeH});

    if (m_errorTitle->isVisible()) {
        const ui::Theme& theme = ui::Theme::current();
        const double maxW = std::max(120.0, rect.width - 48.0);
        m_errorTitle->setColor(ui::Color {255, 255, 255, 235});
        m_errorDetail->setColor(ui::Color {255, 255, 255, 165});
        const ui::SizeF th = m_errorTitle->sizeHint();
        const double dh = m_errorDetail->isVisible() ? m_errorDetail->heightForWidth(maxW) : 0.0;
        const double totalH = th.height + (dh > 0 ? 6.0 + dh : 0.0);
        double y = centeredStart(rect.height, totalH);
        m_errorTitle->setGeometry({centeredStart(rect.width, std::min(th.width, maxW)), y,
                                   std::min(th.width, maxW), th.height});
        y += th.height + 6.0;
        m_errorDetail->setGeometry({centeredStart(rect.width, maxW), y, maxW, dh});
        (void)theme;
    }
}

void VideoPage::paint(ui::Painter& painter)
{
    if (!usesSurface())
        painter.fillRect(localRect(), ui::Color {0, 0, 0, 255});
}
