// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "base/signal.h"
#include "ui/raster_image.h"
#include "ui/view.h"

#include <functional>
#include <memory>
#include <string>
#include <vector>

class Player;

namespace cutefish::ui {
class BusyIndicator;
class Label;
}

// Plays videos inside Preview by reusing Miyoru OS Video Player's libmpv backend,
// Wayland GL Subsurface / SoftwareVideo fallback, and Thumbnailer frame extraction,
// with touchscreen pinch-to-zoom, 1-finger pan when zoomed, and touch HUD controls.
class VideoPage : public cutefish::ui::View
{
public:
    VideoPage();
    ~VideoPage() override;

    static bool isVideoFile(const std::string& path);
    static std::vector<std::string> supportedPatterns();
    static std::vector<std::string> supportedMimeTypes();
    static cutefish::ui::RasterImage extractThumbnail(const std::string& path);

    void load(const std::string& path);
    void clear();

    const std::string& path() const { return m_path; }
    bool isReady() const { return m_ready; }
    bool hasFailed() const { return m_failed; }
    bool usesSurface() const;

    Player& player() { return *m_player; }
    const Player& player() const { return *m_player; }

    double zoom() const { return m_zoom; }
    double panX() const { return m_panX; }
    double panY() const { return m_panY; }
    void zoomBy(double factor, cutefish::ui::PointF anchor);
    void zoomTo(double zoom, cutefish::ui::PointF anchor);
    void zoomToFit();
    cutefish::ui::PointF center() const;

    void togglePlayPause();
    void seekBy(double seconds);
    void toggleMute();
    void setVolume(int volume);
    void stepVolume(int delta);
    void cycleSpeed();

    void setTopInset(double inset);
    void setBottomInset(double inset);
    void setControlsVisible(bool visible);
    void retranslate();

    std::function<void()> onStateChanged;
    std::function<void()> onSurfaceChanged;
    std::function<void(cutefish::ui::PointF)> onContextMenuRequested;

protected:
    void layout() override;
    void paint(cutefish::ui::Painter& painter) override;

private:
    class VideoCanvas;
    class VideoHud;
    class ZoomBadge;

    void onPlayerChanged(int property);
    void onFileLoaded();
    void onPlaybackFailed(const std::string& message);
    void applyTransform();
    void clampPan();
    cutefish::ui::SizeF fittedVideoSize() const;
    void panBy(double dx, double dy);
    void updateHud();

    std::unique_ptr<Player> m_player;
    VideoCanvas* m_canvas = nullptr;
    VideoHud* m_hud = nullptr;
    ZoomBadge* m_zoomBadge = nullptr;
    cutefish::ui::BusyIndicator* m_busy = nullptr;
    cutefish::ui::Label* m_errorTitle = nullptr;
    cutefish::ui::Label* m_errorDetail = nullptr;

    std::string m_path;
    std::string m_errorMessage;
    bool m_ready = false;
    bool m_failed = false;
    bool m_controlsVisible = true;
    double m_topInset = 0;
    double m_bottomInset = 36;
    double m_zoom = 1.0;
    double m_panX = 0.0;
    double m_panY = 0.0;

    std::vector<cutefish::base::Subscription> m_connections;
};
