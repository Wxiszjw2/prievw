// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#include "floatingpanel.h"
#include "previewsettings.h"

#include "base/i18n.h"
#include "ui/cell_layout.h"
#include "ui/color_provider.h"
#include "ui/dialog_window.h"
#include "ui/label.h"
#include "ui/painter.h"
#include "ui/popup_glass.h"
#include "ui/slider.h"
#include "ui/switch.h"
#include "ui/theme.h"
#include "ui/window.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

using namespace cutefish;
using cutefish::i18n::tr;
using ui::rounding::centeredStart;

static constexpr double kPanelWidth = 328.0;
static constexpr double kPanelHeight = 278.0;
static constexpr double kPad = 14.0;
static constexpr double kCardPadX = 12.0;
static constexpr double kCardPadY = 10.0;

namespace {

class PillButton : public ui::View
{
public:
    explicit PillButton(std::string text)
        : m_text(std::move(text))
    {
        setTracksHover(true);
        m_label = addChild<ui::Label>(m_text);
        m_label->setFontSize(11.5);
        m_label->setWeight(600);
        m_label->setElide(ui::Label::Elide::None);
        m_label->setTextAlignment(ui::Label::TextAlignment::Center);
    }

    void setActive(bool active)
    {
        if (m_active == active)
            return;
        m_active = active;
        requestPaint();
        requestLayout();
    }

    double naturalWidth() const
    {
        return std::ceil(m_label->sizeHint().width) + 14.0;
    }

    bool acceptsPointer() const override { return true; }
    std::function<void()> onClicked;

protected:
    void layout() override
    {
        const ui::Theme& theme = ui::Theme::current();
        m_label->setColor(m_active ? ui::Color {255, 255, 255, 255} : theme.text);
        const ui::SizeF lh = m_label->sizeHint();
        m_label->setGeometry({4.0, centeredStart(geometry().height, lh.height),
                              std::max(0.0, geometry().width - 8.0), lh.height});
    }

    void paint(ui::Painter& painter) override
    {
        const ui::Theme& theme = ui::Theme::current();
        const ui::RectF rect = localRect();
        const ui::Color bg = m_active ? theme.highlight
                : m_pressed           ? theme.text.withAlpha(0.18)
                : m_hovered           ? theme.text.withAlpha(0.12)
                                      : theme.text.withAlpha(0.07);
        const ui::Color border = m_active ? theme.highlight : theme.text.withAlpha(0.16);
        painter.drawRoundedRect(rect, {7.0, 0, ui::Corners::Circular}, bg, 1.0, border);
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
    std::string m_text;
    ui::Label* m_label = nullptr;
    bool m_hovered = false;
    bool m_pressed = false;
    bool m_active = false;
};

} // namespace

class FloatingPanel::Content : public ui::View
{
public:
    explicit Content(FloatingPanel& owner)
        : m_owner(owner)
    {
        m_floatTitle = addChild<ui::Label>(tr("Always on Top"));
        m_floatTitle->setWeight(600);
        m_floatTitle->setFontSize(13.0);
        m_floatTitle->setElide(ui::Label::Elide::None);

        m_floatSubtitle = addChild<ui::Label>(tr("Float window above other apps"));
        m_floatSubtitle->setFontSize(11.0);
        m_floatSubtitle->setElide(ui::Label::Elide::None);

        m_floatSwitch = addChild<ui::Switch>();
        m_floatSwitch->onToggled = [this](bool checked) {
            if (m_owner.onFloatingChanged)
                m_owner.onFloatingChanged(checked);
        };

        m_opacityTitle = addChild<ui::Label>(tr("Window Transparency"));
        m_opacityTitle->setWeight(600);
        m_opacityTitle->setFontSize(13.0);
        m_opacityTitle->setElide(ui::Label::Elide::None);

        m_opacityValue = addChild<ui::Label>("100%");
        m_opacityValue->setFontSize(12.5);
        m_opacityValue->setWeight(700);
        m_opacityValue->setElide(ui::Label::Elide::None);

        m_opacityHint = addChild<ui::Label>(tr("Opacity 25% – 100% (Ctrl+[ / Ctrl+])"));
        m_opacityHint->setFontSize(11.0);
        m_opacityHint->setElide(ui::Label::Elide::None);

        m_slider = addChild<ui::Slider>();
        m_slider->setRange(PreviewSettings::kMinOpacity, PreviewSettings::kMaxOpacity);
        m_slider->setStepSize(0.01);
        m_slider->setSnapMode(ui::Slider::SnapMode::NoSnap);
        m_slider->onMoved = [this](double value) {
            updateOpacityText(value);
            if (m_owner.onOpacityChanged)
                m_owner.onOpacityChanged(value);
        };

        for (double p : {0.30, 0.50, 0.75, 1.00}) {
            auto* btn = addChild<PillButton>(std::to_string(int(std::round(p * 100))) + "%");
            btn->onClicked = [this, p] {
                m_slider->setValue(p);
                updateOpacityText(p);
                if (m_owner.onOpacityChanged)
                    m_owner.onOpacityChanged(p);
            };
            m_opacityPresets.emplace_back(p, btn);
        }

        m_sizeTitle = addChild<ui::Label>(tr("Window Size"));
        m_sizeTitle->setWeight(600);
        m_sizeTitle->setFontSize(13.0);
        m_sizeTitle->setElide(ui::Label::Elide::None);

        m_sizeHint = addChild<ui::Label>(tr("Drag corners or choose size"));
        m_sizeHint->setFontSize(10.5);
        m_sizeHint->setElide(ui::Label::Elide::None);

        m_shrinkBtn = addChild<PillButton>("-");
        m_shrinkBtn->onClicked = [this] {
            if (m_owner.onResizeStep)
                m_owner.onResizeStep(0.84);
        };
        m_growBtn = addChild<PillButton>("+");
        m_growBtn->onClicked = [this] {
            if (m_owner.onResizeStep)
                m_owner.onResizeStep(1.18);
        };

        struct Preset
        {
            std::string label;
            ui::SizeF size;
        };
        for (const Preset& ps : {Preset {tr("Mini"), {360, 280}},
                                 Preset {tr("Medium"), {640, 480}},
                                 Preset {tr("Large"), {960, 700}}}) {
            auto* btn = addChild<PillButton>(ps.label);
            btn->onClicked = [this, s = ps.size] {
                if (m_owner.onResizePreset)
                    m_owner.onResizePreset(s);
            };
            m_sizePresets.push_back(btn);
        }
    }

    void setValues(bool floating, double opacity)
    {
        m_floatSwitch->setChecked(floating);
        m_slider->setValue(opacity);
        updateOpacityText(opacity);
    }

    double requiredHeight() const
    {
        const double ftH = m_floatTitle->sizeHint().height;
        const double fsH = m_floatSubtitle->sizeHint().height;
        const double swH = m_floatSwitch->sizeHint().height;
        const double card1H = kCardPadY * 2 + std::max(swH, ftH + 2.0 + fsH);

        const double otH = m_opacityTitle->sizeHint().height;
        const double ohH = m_opacityHint->sizeHint().height;
        const double slH = std::max(26.0, m_slider->sizeHint().height);
        const double card2H = kCardPadY * 2 + otH + 2.0 + ohH + 6.0 + slH + 6.0 + 26.0;

        const double stH = m_sizeTitle->sizeHint().height;
        const double shH = m_sizeHint->sizeHint().height;
        const double card3H = kCardPadY * 2 + stH + 2.0 + shH + 8.0 + 28.0;

        return kPad * 2 + card1H + 10.0 + card2H + 10.0 + card3H;
    }

protected:
    void layout() override
    {
        const ui::Theme& theme = ui::Theme::current();
        const ui::RectF fullRect = localRect();
        if (window())
            window()->setBackgroundBlur(fullRect, theme.windowRadius);

        const double w = fullRect.width;
        const double cardW = std::max(0.0, w - 2 * kPad);
        const double innerW = std::max(0.0, cardW - 2 * kCardPadX);
        double y = kPad;

        m_floatTitle->setColor(theme.text);
        m_floatSubtitle->setColor(theme.text.withAlpha(0.78));
        m_opacityTitle->setColor(theme.text);
        m_opacityHint->setColor(theme.text.withAlpha(0.78));
        m_opacityValue->setColor(theme.highlight);
        m_sizeTitle->setColor(theme.text);
        m_sizeHint->setColor(theme.text.withAlpha(0.78));

        // Card 1: Floating
        const ui::SizeF swSize = m_floatSwitch->sizeHint();
        const ui::SizeF ftSize = m_floatTitle->sizeHint();
        const ui::SizeF fsSize = m_floatSubtitle->sizeHint();
        const double textColH = ftSize.height + 2.0 + fsSize.height;
        const double card1InnerH = std::max(swSize.height, textColH);
        m_card1Rect = {kPad, y, cardW, card1InnerH + 2 * kCardPadY};
        const double c1x = m_card1Rect.x + kCardPadX;
        const double c1y = m_card1Rect.y + kCardPadY;
        const double c1TextW = std::max(0.0, innerW - swSize.width - 10.0);
        const double textTop = c1y + centeredStart(card1InnerH, textColH);
        m_floatTitle->setGeometry({c1x, textTop, c1TextW, ftSize.height});
        m_floatSubtitle->setGeometry({c1x, textTop + ftSize.height + 2.0, c1TextW, fsSize.height});
        m_floatSwitch->setGeometry({m_card1Rect.right() - kCardPadX - swSize.width,
                                    c1y + centeredStart(card1InnerH, swSize.height),
                                    swSize.width, swSize.height});
        y = m_card1Rect.bottom() + 10.0;

        // Card 2: Opacity
        const ui::SizeF otSize = m_opacityTitle->sizeHint();
        const ui::SizeF ovSize = m_opacityValue->sizeHint();
        const ui::SizeF ohSize = m_opacityHint->sizeHint();
        const double sliderH = std::max(26.0, m_slider->sizeHint().height);
        const double card2InnerH = otSize.height + 2.0 + ohSize.height + 6.0 + sliderH + 6.0 + 26.0;
        m_card2Rect = {kPad, y, cardW, card2InnerH + 2 * kCardPadY};
        const double c2x = m_card2Rect.x + kCardPadX;
        double cy = m_card2Rect.y + kCardPadY;
        const double ovW = std::ceil(ovSize.width) + 4.0;
        m_opacityTitle->setGeometry({c2x, cy, std::max(0.0, innerW - ovW - 8.0), otSize.height});
        m_opacityValue->setGeometry({m_card2Rect.right() - kCardPadX - ovW, cy, ovW, ovSize.height});
        cy += std::max(otSize.height, ovSize.height) + 2.0;
        m_opacityHint->setGeometry({c2x, cy, innerW, ohSize.height});
        cy += ohSize.height + 6.0;
        m_slider->setGeometry({c2x, cy, innerW, sliderH});
        cy += sliderH + 6.0;

        const double gap = 6.0;
        const double pillW = (innerW - gap * 3) / 4.0;
        for (size_t i = 0; i < m_opacityPresets.size(); ++i)
            m_opacityPresets[i].second->setGeometry({c2x + double(i) * (pillW + gap), cy, pillW, 26.0});
        y = m_card2Rect.bottom() + 10.0;

        // Card 3: Window Size
        const ui::SizeF stSize = m_sizeTitle->sizeHint();
        const ui::SizeF shSize = m_sizeHint->sizeHint();
        const double card3InnerH = stSize.height + 2.0 + shSize.height + 8.0 + 28.0;
        m_card3Rect = {kPad, y, cardW, card3InnerH + 2 * kCardPadY};
        const double c3x = m_card3Rect.x + kCardPadX;
        double s3y = m_card3Rect.y + kCardPadY;
        m_sizeTitle->setGeometry({c3x, s3y, innerW, stSize.height});
        s3y += stSize.height + 2.0;
        m_sizeHint->setGeometry({c3x, s3y, innerW, shSize.height});
        s3y += shSize.height + 8.0;

        const double stepW = 34.0;
        m_shrinkBtn->setGeometry({c3x, s3y, stepW, 28.0});
        m_growBtn->setGeometry({c3x + stepW + gap, s3y, stepW, 28.0});
        const double remX = c3x + (stepW + gap) * 2;
        const double remAvail = std::max(0.0, m_card3Rect.right() - kCardPadX - remX - gap * 2);
        double natTotal = 0;
        for (PillButton* btn : m_sizePresets)
            natTotal += btn->naturalWidth();
        double px = remX;
        for (size_t i = 0; i < m_sizePresets.size(); ++i) {
            const double pw = natTotal > 0
                    ? remAvail * (m_sizePresets[i]->naturalWidth() / natTotal)
                    : remAvail / double(m_sizePresets.size());
            m_sizePresets[i]->setGeometry({px, s3y, pw, 28.0});
            px += pw + gap;
        }
    }

    void paint(ui::Painter& painter) override
    {
        const ui::Theme& theme = ui::Theme::current();
        const ui::RectF rect = localRect();
        const ui::Corners corners = theme.continuousCorners ? ui::Corners::Continuous : ui::Corners::Circular;
        const bool glassAvail = window() && window()->backgroundGlassAvailable();
        if (glassAvail && m_glassDarkMode != theme.darkMode) {
            m_glassDarkMode = theme.darkMode;
            ui::GlassMaterial glass = ui::popupGlass(theme.darkMode);
            glass.tintAlpha = 0.84;
            window()->setBackgroundGlass(glass);
        }
        const ui::Color bg = theme.background.withAlpha(glassAvail ? (theme.darkMode ? 0.56 : 0.72) : 0.96);
        painter.drawRoundedRect(rect, {theme.windowRadius, 0, corners}, bg, 1.0,
                                theme.text.withAlpha(theme.darkMode ? 0.16 : 0.12));

        const ui::Color cardBg = theme.secondBackground.withAlpha(theme.darkMode ? 0.72 : 0.84);
        const ui::Color cardBorder = theme.text.withAlpha(theme.darkMode ? 0.14 : 0.10);
        for (const ui::RectF& card : {m_card1Rect, m_card2Rect, m_card3Rect}) {
            if (card.width > 0 && card.height > 0)
                painter.drawRoundedRect(card, {theme.mediumRadius, 0, corners}, cardBg, 1.0, cardBorder);
        }
    }

private:
    void updateOpacityText(double opacity)
    {
        const int pct = int(std::round(opacity * 100.0));
        m_opacityValue->setText(std::to_string(pct) + "%");
        for (const auto& [val, btn] : m_opacityPresets)
            btn->setActive(std::abs(val - opacity) < 0.02);
        requestLayout();
    }

    FloatingPanel& m_owner;
    std::optional<bool> m_glassDarkMode;
    ui::RectF m_card1Rect;
    ui::RectF m_card2Rect;
    ui::RectF m_card3Rect;
    ui::Label* m_floatTitle = nullptr;
    ui::Label* m_floatSubtitle = nullptr;
    ui::Switch* m_floatSwitch = nullptr;
    ui::Label* m_opacityTitle = nullptr;
    ui::Label* m_opacityValue = nullptr;
    ui::Label* m_opacityHint = nullptr;
    ui::Slider* m_slider = nullptr;
    std::vector<std::pair<double, PillButton*>> m_opacityPresets;
    ui::Label* m_sizeTitle = nullptr;
    ui::Label* m_sizeHint = nullptr;
    PillButton* m_shrinkBtn = nullptr;
    PillButton* m_growBtn = nullptr;
    std::vector<PillButton*> m_sizePresets;
};

FloatingPanel::FloatingPanel(ui::Window* parent, ui::View* anchor)
    : m_parent(parent)
    , m_anchor(anchor)
{
}

FloatingPanel::~FloatingPanel() = default;

void FloatingPanel::show(bool floating, double opacity)
{
    if (isOpen()) {
        close();
        return;
    }
    const ui::PointF origin = m_anchor->mapToWindow({});
    ui::PopupPlacement placement;
    placement.anchorRect = {origin.x, origin.y, m_anchor->geometry().width, m_anchor->geometry().height};
    placement.anchor = ui::PopupAnchor::BottomRight;
    placement.gravity = ui::PopupAnchor::BottomLeft;
    placement.offset = {0, 6};

    m_popup = ui::Window::createPopup(m_parent, placement, true);
    ui::PopupGlass::prepare(*m_popup);
    m_popup->setOpacity(1.0);
    auto content = std::make_unique<Content>(*this);
    m_content = content.get();
    m_popup->setContentView(std::move(content));
    m_content->setValues(floating, opacity);
    const double h = std::max(kPanelHeight, std::ceil(m_content->requiredHeight()));
    m_popup->resize({kPanelWidth, h});
    m_popup->setBackgroundBlur({0, 0, kPanelWidth, h}, ui::Theme::current().windowRadius);
    m_popup->onCloseRequested = [this] { close(); };
    m_popup->show();
}

void FloatingPanel::close()
{
    if (!m_popup)
        return;
    m_content = nullptr;
    m_popup.reset();
    if (onClosed)
        onClosed();
}

bool FloatingPanel::isOpen() const
{
    return m_popup != nullptr && !m_popup->isHidden();
}

void FloatingPanel::setValues(bool floating, double opacity)
{
    if (m_content)
        m_content->setValues(floating, opacity);
}
