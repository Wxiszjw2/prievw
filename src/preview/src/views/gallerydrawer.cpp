// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#include "gallerydrawer.h"
#include "cards.h"
#include "docconverter.h"
#include "imagesequence.h"
#include "pdfdocument.h"
#include "syntax.h"
#include "videopage.h"

#include "cutefish/pdf/document.h"

#include "base/i18n.h"
#include "base/mime_database.h"
#include "ui/cell_layout.h"
#include "ui/color_provider.h"
#include "ui/dialog_window.h"
#include "ui/icon.h"
#include "ui/image_view.h"
#include "ui/label.h"
#include "ui/painter.h"
#include "ui/text_layout.h"
#include "ui/theme.h"
#include "ui/window.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>

using namespace cutefish;
using cutefish::i18n::format;
using cutefish::i18n::tr;
using ui::rounding::centeredStart;

namespace fs = std::filesystem;

static constexpr double kSheetHeaderHeight = 46.0;
static constexpr double kGridPadding = 14.0;
static constexpr double kCardGap = 10.0;
static constexpr double kCardTargetWidth = 134.0;
static constexpr double kCardHeight = 148.0;
static constexpr double kPreviewHeight = 92.0;

// --- GalleryHandle ---

GalleryHandle::GalleryHandle()
{
    setTouchDragControl(true);
    setTracksHover(true);
    m_label = addChild<ui::Label>();
    m_label->setFontSize(10.5);
    m_label->setWeight(600);
    m_label->setVisible(false);
    retranslate();
}

void GalleryHandle::setItemCount(size_t count)
{
    if (m_count == count)
        return;
    m_count = count;
    retranslate();
}

void GalleryHandle::retranslate()
{
    if (m_count > 0)
        m_label->setText(format(tr("Gallery ({count})"), {{"count", std::to_string(m_count)}}));
    else
        m_label->setText(tr("Gallery"));
    requestLayout();
    requestPaint();
}

void GalleryHandle::layout()
{
    const ui::Theme& theme = ui::Theme::current();
    const bool active = m_hovered || m_pressed;
    m_label->setVisible(active);
    if (!active)
        return;
    m_label->setColor(theme.text.withAlpha(0.85));
    const ui::SizeF lh = m_label->sizeHint();
    const double w = geometry().width;
    const double lw = std::min(lh.width, std::max(0.0, w - 16.0));
    m_label->setGeometry({centeredStart(w, lw), centeredStart(geometry().height, lh.height) - 2.0, lw, lh.height});
}

void GalleryHandle::paint(ui::Painter& painter)
{
    const ui::Theme& theme = ui::Theme::current();
    const ui::RectF rect = localRect();
    if (m_hovered || m_pressed) {
        const ui::Color bg = theme.secondBackground.withAlpha(m_pressed ? 0.88 : 0.72);
        const ui::Color border = theme.text.withAlpha(theme.darkMode ? 0.16 : 0.12);
        painter.drawRoundedRect(rect, {rect.height * 0.5, 0, ui::Corners::Circular}, bg, 1.0, border);
        return;
    }
    // Subtle edge indicator bar when idle so content stays unobstructed.
    const double pillW = std::min(40.0, std::max(24.0, rect.width * 0.42));
    const ui::RectF pill {centeredStart(rect.width, pillW), rect.height - 6.5, pillW, 3.5};
    painter.drawRoundedRect(pill, {1.75, 0, ui::Corners::Circular}, theme.text.withAlpha(0.24),
                            0.75, theme.background.withAlpha(0.32));
}

void GalleryHandle::pointerEnter()
{
    m_hovered = true;
    requestLayout();
    requestPaint();
}

void GalleryHandle::pointerLeave()
{
    m_hovered = false;
    requestLayout();
    requestPaint();
}

void GalleryHandle::pointerPress(const ui::PointerEvent& event)
{
    if (event.button != ui::MouseButton::Left)
        return;
    m_pressed = true;
    m_dragged = false;
    m_pressWindowY = mapToWindow(event.position).y;
    m_lastWindowY = m_pressWindowY;
    requestLayout();
    requestPaint();
}

void GalleryHandle::pointerMove(const ui::PointerEvent& event)
{
    if (!m_pressed)
        return;
    const double wy = mapToWindow(event.position).y;
    const double totalDy = wy - m_pressWindowY;
    const double deltaY = wy - m_lastWindowY;
    m_lastWindowY = wy;
    if (!m_dragged && std::abs(totalDy) > 6.0)
        m_dragged = true;
    if (m_dragged && onDragMoved)
        onDragMoved(deltaY);
}

void GalleryHandle::pointerRelease(const ui::PointerEvent& event)
{
    if (!m_pressed)
        return;
    m_pressed = false;
    requestLayout();
    requestPaint();
    const double totalDy = mapToWindow(event.position).y - m_pressWindowY;
    if (m_dragged) {
        if (onDragEnded)
            onDragEnded(totalDy);
    } else if (localRect().contains(event.position) && onClicked) {
        onClicked();
    }
}

// --- GalleryDrawer subviews ---

class GalleryDrawer::SheetBar : public ui::View
{
public:
    SheetBar() { setTouchDragControl(true); }
    bool acceptsPointer() const override { return true; }

    std::function<void(double deltaY)> onDragMoved;
    std::function<void(double totalDy)> onDragEnded;

protected:
    void paint(ui::Painter& painter) override
    {
        const ui::Theme& theme = ui::Theme::current();
        const double pillW = 42.0;
        painter.fillRoundedRect({centeredStart(geometry().width, pillW), 6.0, pillW, 4.0}, 2.0,
                                theme.text.withAlpha(0.28));
        const double line = 1.0 / painter.scale();
        painter.fillRect({0, geometry().height - line, geometry().width, line},
                         theme.text.withAlpha(theme.darkMode ? 0.1 : 0.08));
    }

    void pointerPress(const ui::PointerEvent& event) override
    {
        if (event.button != ui::MouseButton::Left)
            return;
        m_pressed = true;
        m_dragged = false;
        m_pressWindowY = mapToWindow(event.position).y;
        m_lastWindowY = m_pressWindowY;
    }

    void pointerMove(const ui::PointerEvent& event) override
    {
        if (!m_pressed)
            return;
        const double wy = mapToWindow(event.position).y;
        const double totalDy = wy - m_pressWindowY;
        const double dy = wy - m_lastWindowY;
        m_lastWindowY = wy;
        if (!m_dragged && std::abs(totalDy) > 6.0)
            m_dragged = true;
        if (m_dragged && onDragMoved)
            onDragMoved(dy);
    }

    void pointerRelease(const ui::PointerEvent& event) override
    {
        if (!m_pressed)
            return;
        m_pressed = false;
        const double totalDy = mapToWindow(event.position).y - m_pressWindowY;
        if (m_dragged && onDragEnded)
            onDragEnded(totalDy);
    }

private:
    bool m_pressed = false;
    bool m_dragged = false;
    double m_pressWindowY = 0;
    double m_lastWindowY = 0;
};

class GalleryDrawer::Sheet : public ui::View
{
public:
    bool acceptsPointer() const override { return true; }

protected:
    void paint(ui::Painter& painter) override
    {
        const ui::Theme& theme = ui::Theme::current();
        const ui::RectF rect = localRect();
        const double radius = theme.bigRadius;
        const ui::Corners corners = theme.continuousCorners ? ui::Corners::Continuous : ui::Corners::Circular;
        painter.drawShadow(rect, radius, 12.0, ui::Color {0, 0, 0, 255}.withAlpha(theme.darkMode ? 0.5 : 0.2), {0, -2});
        const ui::Color bg = theme.background.withAlpha(0.95);
        const ui::Color border = theme.text.withAlpha(theme.darkMode ? 0.14 : 0.1);
        painter.drawRoundedRect({rect.x, rect.y, rect.width, rect.height + radius}, {radius, 0, corners}, bg, 1.0, border);
    }
};

class GalleryDrawer::Card : public ui::View
{
public:
    enum class Kind {
        Image,
        Video,
        Document,
        Code,
        Other,
    };

    Card(GalleryDrawer& drawer, std::string path)
        : m_drawer(drawer)
        , m_path(std::move(path))
    {
        setTracksHover(true);
        const fs::path fp(m_path);
        const std::string name = fp.filename().string();

        if (ImageSequence::isImage(m_path)) {
            m_kind = Kind::Image;
            m_badge = "IMG";
            m_badgeColor = ui::Color::rgb(0x0EA5E9);
            m_image = addChild<ui::ImageView>();
            m_image->setThumbnail(true);
            m_image->setFillMode(ui::ImageView::FillMode::PreserveAspectCrop);
            m_image->setSource(m_path);
        } else if (VideoPage::isVideoFile(m_path)) {
            m_kind = Kind::Video;
            m_badge = DocConverter::shortBadge(m_path);
            if (m_badge.empty() || m_badge == "FILE")
                m_badge = "VID";
            m_badgeColor = ui::Color::rgb(0xE11D48);
            m_playIcon = addChild<ui::Icon>("play", 18);
            m_playIcon->setColor(ui::Color {255, 255, 255, 240});
        } else if (DocConverter::isPdfOrDocument(m_path)) {
            m_kind = Kind::Document;
            m_badge = DocConverter::shortBadge(m_path);
            m_badgeColor = DocConverter::badgeColor(m_path);
        } else if (Syntax::isCodeOrTextFile(m_path)) {
            m_kind = Kind::Code;
            const std::string langId = Syntax::detect(name);
            m_badge = Syntax::shortBadge(m_path, langId);
            m_badgeColor = Syntax::badgeColor(langId);
        } else {
            m_kind = Kind::Other;
            m_badge = DocConverter::shortBadge(m_path);
            m_badgeColor = ui::Color::rgb(0x64748B);
            m_icon = addChild<ui::ThemeIcon>(std::string(), 40);
            m_icon->setImageProviderLookup(true);
            const std::string mime = base::mime::typeForFileName(name);
            const std::string icon = mime.empty() ? std::string() : base::mime::iconName(mime);
            m_icon->setIconName(icon.empty() ? "application-octet-stream" : icon);
        }

        m_name = addChild<ui::Label>(name);
        m_name->setWeight(600);
        m_name->setFontSize(12.0);
        m_name->setElide(ui::Label::Elide::Middle);

        m_sub = addChild<ui::Label>(m_badge);
        m_sub->setFontSize(10.5);
        m_sub->setElide(ui::Label::Elide::Right);

        m_remove = addChild<RoundButton>(22);
        m_remove->setGlyph("close", 11);
        m_remove->onClicked = [this] {
            if (m_drawer.onItemRemoved)
                m_drawer.onItemRemoved(m_path);
        };
    }

    const std::string& path() const { return m_path; }
    bool acceptsPointer() const override { return true; }

    void setActive(bool active)
    {
        if (m_active == active)
            return;
        m_active = active;
        requestPaint();
    }

protected:
    void layout() override
    {
        const ui::Theme& theme = ui::Theme::current();
        const ui::RectF rect = localRect();
        const ui::RectF prevBox {8.0, 8.0, std::max(0.0, rect.width - 16.0), kPreviewHeight - 8.0};
        if (m_image)
            m_image->setGeometry(prevBox);
        if (m_playIcon) {
            m_playIcon->setColor(ui::Color {255, 255, 255, 240});
            m_playIcon->setGeometry({prevBox.x + centeredStart(prevBox.width, 18) + 1.0,
                                     prevBox.y + centeredStart(prevBox.height, 18), 18, 18});
        }
        if (m_icon)
            m_icon->setGeometry({prevBox.x + centeredStart(prevBox.width, 40),
                                 prevBox.y + centeredStart(prevBox.height, 40), 40, 40});
        m_remove->setGeometry({rect.width - 26.0, 4.0, 22.0, 22.0});

        m_name->setColor(theme.text);
        m_sub->setColor(theme.text.withAlpha(0.55));
        const double textW = std::max(0.0, rect.width - 16.0);
        const ui::SizeF nh = m_name->sizeHint();
        const ui::SizeF sh = m_sub->sizeHint();
        m_name->setGeometry({8.0, kPreviewHeight + 8.0, textW, nh.height});
        m_sub->setGeometry({8.0, kPreviewHeight + 8.0 + nh.height + 2.0, textW, sh.height});
    }

    void paint(ui::Painter& painter) override
    {
        const ui::Theme& theme = ui::Theme::current();
        const ui::RectF rect = localRect();
        const ui::Corners corners = theme.continuousCorners ? ui::Corners::Continuous : ui::Corners::Circular;
        const ui::Color cardBg = theme.secondBackground.withAlpha(m_pressed ? 0.95 : m_hovered ? 0.92 : 0.85);
        const ui::Color border = m_active ? theme.highlight : theme.text.withAlpha(theme.darkMode ? 0.14 : 0.1);
        painter.drawRoundedRect(rect, {theme.mediumRadius, 0, corners}, cardBg, m_active ? 2.0 : 1.0, border);

        const ui::RectF prevBox {8.0, 8.0, std::max(0.0, rect.width - 16.0), kPreviewHeight - 8.0};
        const ui::Color boxBg = theme.background.withAlpha(theme.darkMode ? 0.9 : 0.95);
        painter.drawRoundedRect(prevBox, {theme.smallRadius, 0, corners}, boxBg, 1.0,
                                theme.text.withAlpha(0.08));

        if (m_kind == Kind::Document || m_kind == Kind::Video) {
            const auto it = m_drawer.m_pdfThumbs.find(m_path);
            if (it != m_drawer.m_pdfThumbs.end() && !it->second.isNull()) {
                painter.save();
                painter.clipRoundedRect(prevBox, theme.smallRadius, corners);
                const double iw = it->second.width();
                const double ih = it->second.height();
                const double scale = m_kind == Kind::Video
                        ? std::max(prevBox.width / std::max(1.0, iw), prevBox.height / std::max(1.0, ih))
                        : std::min(prevBox.width / std::max(1.0, iw), prevBox.height / std::max(1.0, ih));
                const double dw = iw * scale;
                const double dh = ih * scale;
                painter.drawImage(it->second.skImage(),
                                  {prevBox.x + (prevBox.width - dw) * 0.5,
                                   prevBox.y + (prevBox.height - dh) * 0.5, dw, dh});
                painter.restore();
            } else if (m_kind == Kind::Video) {
                painter.fillRoundedRect(prevBox, theme.smallRadius, ui::Color {24, 24, 30, 240});
            } else {
                // Crisp document placeholder lines while page 1 thumbnail renders.
                for (int row = 0; row < 4; ++row) {
                    const double lw = prevBox.width * (row == 0 ? 0.55 : row == 3 ? 0.45 : 0.72);
                    painter.fillRoundedRect({prevBox.x + 12.0, prevBox.y + 16.0 + row * 12.0, lw, 5.0}, 2.5,
                                            theme.text.withAlpha(row == 0 ? 0.25 : 0.12));
                }
            }
            if (m_kind == Kind::Video) {
                const ui::RectF badgeCircle {prevBox.x + centeredStart(prevBox.width, 32.0),
                                             prevBox.y + centeredStart(prevBox.height, 32.0), 32.0, 32.0};
                painter.fillRoundedRect(badgeCircle, 16.0, ui::Color {0, 0, 0, 145});
            }
        } else if (m_kind == Kind::Code) {
            const auto it = m_drawer.m_codeSnippets.find(m_path);
            if (it != m_drawer.m_codeSnippets.end()) {
                painter.save();
                painter.clipRoundedRect(prevBox, theme.smallRadius, corners);
                ui::FontSpec font = ui::systemFixedFont();
                font.pointSize = 7.5;
                const double scale = painter.scale();
                const SyntaxLanguage* lang = Syntax::language(it->second.languageId);
                Syntax::State state = 0;
                double ly = prevBox.y + 6.0;
                for (const std::string& line : it->second.lines) {
                    std::vector<SyntaxSpan> spans;
                    if (lang)
                        state = Syntax::highlight(lang, line, state, &spans);
                    ui::TextLayout layout(line, font, scale, true);
                    layout.setWrap(ui::TextLayout::Wrap::None);
                    layout.setDefaultColor(theme.text.withAlpha(0.85));
                    std::vector<ui::TextFormatRange> fmts;
                    for (const SyntaxSpan& sp : spans) {
                        ui::TextFormatRange r;
                        r.start = size_t(sp.start);
                        r.length = size_t(sp.length);
                        r.color = Syntax::styleColor(sp.style, theme.darkMode);
                        fmts.push_back(r);
                    }
                    layout.setFormats(std::move(fmts));
                    layout.beginLayout();
                    layout.createLine(1000.0, {0, 0});
                    layout.endLayout();
                    layout.draw(painter, {prevBox.x + 6.0, ly});
                    ly += 12.0;
                    if (ly > prevBox.bottom() - 8.0)
                        break;
                }
                painter.restore();
            }
        }

        // Colored file type pill in bottom-left of preview area.
        ui::FontSpec bFont;
        bFont.family = theme.fontFamily;
        bFont.pointSize = 8.5;
        bFont.bold = true;
        ui::TextLayout badgeLayout(m_badge, bFont, painter.scale(), true);
        badgeLayout.setDefaultColor(ui::Color {255, 255, 255, 255});
        badgeLayout.beginLayout();
        badgeLayout.createLine(100.0, {0, 0});
        badgeLayout.endLayout();
        const double bw = (badgeLayout.lineCount() > 0 ? badgeLayout.lineAt(0).naturalTextWidth : 24.0) + 10.0;
        const double bh = 16.0;
        const ui::RectF pill {prevBox.x + 5.0, prevBox.bottom() - bh - 5.0, bw, bh};
        painter.fillRoundedRect(pill, 4.0, m_badgeColor.withAlpha(0.92));
        badgeLayout.draw(painter, {pill.x + 5.0, pill.y + 2.0});
    }

    void pointerEnter() override
    {
        m_hovered = true;
        requestPaint();
    }

    void pointerLeave() override
    {
        m_hovered = false;
        requestPaint();
    }

    void pointerPress(const ui::PointerEvent& event) override
    {
        if (event.button != ui::MouseButton::Left)
            return;
        m_pressed = true;
        requestPaint();
    }

    void pointerRelease(const ui::PointerEvent& event) override
    {
        if (!m_pressed)
            return;
        m_pressed = false;
        requestPaint();
        if (localRect().contains(event.position) && m_drawer.onItemActivated)
            m_drawer.onItemActivated(m_path);
    }

private:
    GalleryDrawer& m_drawer;
    std::string m_path;
    Kind m_kind = Kind::Other;
    std::string m_badge;
    ui::Color m_badgeColor;
    ui::ImageView* m_image = nullptr;
    ui::Icon* m_playIcon = nullptr;
    ui::ThemeIcon* m_icon = nullptr;
    ui::Label* m_name = nullptr;
    ui::Label* m_sub = nullptr;
    RoundButton* m_remove = nullptr;
    bool m_hovered = false;
    bool m_pressed = false;
    bool m_active = false;
};

class GalleryDrawer::Grid : public ui::View
{
public:
    explicit Grid(GalleryDrawer& drawer)
        : m_drawer(drawer)
    {
        ui::LayoutHints hints;
        hints.fillWidth = true;
        hints.fillHeight = true;
        setLayoutHints(hints);
    }

    double heightForWidth(double width) const override
    {
        if (m_drawer.m_cards.empty())
            return 220.0;
        const double innerW = std::max(100.0, width - kGridPadding * 2);
        const int cols = std::max(1, int((innerW + kCardGap) / (kCardTargetWidth + kCardGap)));
        const int rows = (int(m_drawer.m_cards.size()) + cols - 1) / cols;
        return kGridPadding * 2 + rows * kCardHeight + std::max(0, rows - 1) * kCardGap;
    }

protected:
    void layout() override
    {
        const double width = geometry().width;
        const double innerW = std::max(100.0, width - kGridPadding * 2);
        const int cols = std::max(1, int((innerW + kCardGap) / (kCardTargetWidth + kCardGap)));
        const double cardW = (innerW - (cols - 1) * kCardGap) / cols;
        for (size_t i = 0; i < m_drawer.m_cards.size(); ++i) {
            const int r = int(i) / cols;
            const int c = int(i) % cols;
            const double x = kGridPadding + c * (cardW + kCardGap);
            const double y = kGridPadding + r * (kCardHeight + kCardGap);
            m_drawer.m_cards[i]->setGeometry({x, y, cardW, kCardHeight});
        }
    }

private:
    GalleryDrawer& m_drawer;
};

// --- GalleryDrawer ---

GalleryDrawer::GalleryDrawer(double headerHeight)
    : m_headerHeight(headerHeight)
{
    setClipsChildren(true);

    m_sheet = addChild<Sheet>();
    m_bar = m_sheet->addChild<SheetBar>();
    m_bar->onDragMoved = [this](double dy) {
        if (onSheetDragMoved)
            onSheetDragMoved(dy);
    };
    m_bar->onDragEnded = [this](double totalDy) {
        if (onSheetDragEnded)
            onSheetDragEnded(totalDy);
    };

    m_title = m_bar->addChild<ui::Label>();
    m_title->setWeight(700);
    m_title->setFontSize(13.5);

    m_addButton = m_bar->addChild<ui::DialogButton>(std::string(), true);
    m_addButton->onClicked = [this] {
        if (onAddRequested)
            onAddRequested();
    };

    m_clearButton = m_bar->addChild<ui::DialogButton>(std::string(), false);
    m_clearButton->onClicked = [this] {
        if (onClearRequested)
            onClearRequested();
    };

    m_closeButton = m_bar->addChild<RoundButton>(28);
    m_closeButton->setGlyph("close", 13);
    m_closeButton->onClicked = [this] {
        if (onCloseRequested)
            onCloseRequested();
    };

    m_scroll = m_sheet->addChild<ui::ScrollView>();
    m_scroll->setScrollDirections(false, true);
    m_grid = m_scroll->setContent<Grid>(*this);

    m_emptyTitle = m_sheet->addChild<ui::Label>();
    m_emptyTitle->setWeight(600);
    m_emptyTitle->setFontSize(15.0);
    m_emptyHint = m_sheet->addChild<ui::Label>();
    m_emptyHint->setElide(ui::Label::Elide::None);
    m_emptyAdd = m_sheet->addChild<ui::DialogButton>(std::string(), true);
    m_emptyAdd->onClicked = [this] {
        if (onAddRequested)
            onAddRequested();
    };

    retranslate();
    setVisible(false);
}

GalleryDrawer::~GalleryDrawer() = default;

void GalleryDrawer::setItems(const std::vector<std::string>& paths)
{
    if (paths == m_paths)
        return;
    m_paths = paths;
    for (Card* card : m_cards)
        m_grid->takeChild(card);
    m_cards.clear();

    for (const std::string& p : m_paths) {
        Card* card = m_grid->addChild<Card>(*this, p);
        card->setActive(p == m_currentPath);
        m_cards.push_back(card);
        requestPreviewFor(p);
    }

    const bool empty = m_paths.empty();
    m_clearButton->setVisible(!empty);
    m_scroll->setVisible(!empty);
    m_emptyTitle->setVisible(empty);
    m_emptyHint->setVisible(empty);
    m_emptyAdd->setVisible(empty);
    retranslate();
    requestLayout();
}

void GalleryDrawer::setCurrentPath(const std::string& path)
{
    m_currentPath = path;
    updateCardVisuals();
}

void GalleryDrawer::updateCardVisuals()
{
    for (Card* card : m_cards)
        card->setActive(card->path() == m_currentPath);
}

void GalleryDrawer::setReveal(double reveal)
{
    reveal = std::clamp(reveal, 0.0, 1.0);
    if (reveal == m_reveal)
        return;
    m_reveal = reveal;
    setVisible(m_reveal > 0.001);
    requestLayout();
    requestPaint();
}

double GalleryDrawer::sheetHeight() const
{
    const double h = geometry().height;
    if (h <= 0)
        return 280.0;
    const double maxH = std::max(140.0, h - m_headerHeight - 16.0);
    return std::min(maxH, std::max(210.0, h * 0.56));
}

void GalleryDrawer::retranslate()
{
    if (m_paths.empty())
        m_title->setText(tr("File Gallery"));
    else
        m_title->setText(format(tr("File Gallery ({count})"), {{"count", std::to_string(m_paths.size())}}));
    m_addButton->setText(tr("+ Add Files"));
    m_clearButton->setText(tr("Clear"));
    m_emptyTitle->setText(tr("No files in gallery yet"));
    m_emptyHint->setText(tr("Add PDF, DOC, PPT, Python/C/C++/C# code, videos, or images."));
    m_emptyAdd->setText(tr("+ Add Files"));
    requestLayout();
}

void GalleryDrawer::requestPreviewFor(const std::string& path)
{
    if (ImageSequence::isImage(path))
        return;
    if (VideoPage::isVideoFile(path)) {
        if (m_pdfThumbs.contains(path) || m_jobs.contains(path))
            return;
        m_jobs[path] = base::ThreadPool::global().run(
                [path] { return VideoPage::extractThumbnail(path); },
                [this, path](ui::RasterImage img) {
                    m_jobs.erase(path);
                    if (!img.isNull()) {
                        m_pdfThumbs[path] = std::move(img);
                        requestPaint();
                    }
                });
        return;
    }
    if (DocConverter::isPdfOrDocument(path)) {
        if (m_pdfThumbs.contains(path) || m_jobs.contains(path))
            return;
        m_jobs[path] = base::ThreadPool::global().run(
                [path] {
                    std::string pdfPath = path;
                    if (DocConverter::isConvertibleDocument(path)) {
                        DocConverter::Result res = DocConverter::convertToPdf(path);
                        if (!res.ok)
                            return ui::RasterImage {};
                        pdfPath = res.pdfPath;
                    }
                    auto opening = pdf::Document::open(pdfPath);
                    if (opening.status != pdf::Document::Status::Opened || !opening.document
                        || opening.document->pageCount() <= 0)
                        return ui::RasterImage {};
                    const base::SizeF pg = opening.document->pageSize(0);
                    const double scale = std::min(220.0 / std::max(1.0, pg.width()),
                                                  160.0 / std::max(1.0, pg.height()));
                    const int w = std::max(1, int(std::round(pg.width() * scale)));
                    const int h = std::max(1, int(std::round(pg.height() * scale)));
                    pdf::Bitmap bmp = opening.document->render(0, scale, {0, 0, w, h});
                    if (bmp.isNull())
                        return ui::RasterImage {};
                    return ui::RasterImage(bmp.width, bmp.height, std::move(bmp.pixels), true);
                },
                [this, path](ui::RasterImage img) {
                    m_jobs.erase(path);
                    if (!img.isNull()) {
                        m_pdfThumbs[path] = std::move(img);
                        requestPaint();
                    }
                });
        return;
    }
    if (Syntax::isCodeOrTextFile(path)) {
        if (m_codeSnippets.contains(path) || m_jobs.contains(path))
            return;
        m_jobs[path] = base::ThreadPool::global().run(
                [path] {
                    CodeSnippet snippet;
                    std::ifstream in(path);
                    std::string line;
                    while (snippet.lines.size() < 6 && std::getline(in, line)) {
                        if (!line.empty() && line.back() == '\r')
                            line.pop_back();
                        if (line.size() > 80)
                            line.resize(80);
                        snippet.lines.push_back(std::move(line));
                    }
                    const std::string first = snippet.lines.empty() ? std::string() : snippet.lines.front();
                    snippet.languageId = Syntax::detect(fs::path(path).filename().string(), first);
                    return snippet;
                },
                [this, path](CodeSnippet snippet) {
                    m_jobs.erase(path);
                    m_codeSnippets[path] = std::move(snippet);
                    requestPaint();
                });
    }
}

void GalleryDrawer::layout()
{
    const ui::RectF rect = localRect();
    const ui::Theme& theme = ui::Theme::current();
    const double sh = sheetHeight();
    const double sheetY = rect.height - sh * m_reveal;
    m_sheet->setGeometry({0, sheetY, rect.width, sh});

    m_bar->setGeometry({0, 0, rect.width, kSheetHeaderHeight});
    const double barW = rect.width;
    const double closeX = barW - 12.0 - 28.0;
    m_closeButton->setGeometry({closeX, 14.0, 28.0, 28.0});

    const ui::SizeF addSize = m_addButton->sizeHint();
    const double addW = std::ceil(addSize.width);
    const double addX = closeX - 8.0 - addW;
    m_addButton->setGeometry({addX, 14.0, addW, 28.0});

    double leftLimit = addX - 8.0;
    if (m_clearButton->isVisible()) {
        const double clearW = std::ceil(m_clearButton->sizeHint().width);
        const double clearX = addX - 6.0 - clearW;
        if (clearX > 100.0) {
            m_clearButton->setGeometry({clearX, 14.0, clearW, 28.0});
            leftLimit = clearX - 8.0;
        } else {
            m_clearButton->setGeometry({0, 0, 0, 0});
        }
    }

    m_title->setColor(theme.text);
    const ui::SizeF th = m_title->sizeHint();
    m_title->setGeometry({14.0, 14.0 + centeredStart(28.0, th.height),
                          std::max(0.0, leftLimit - 14.0), th.height});

    const double bodyH = std::max(0.0, sh - kSheetHeaderHeight);
    m_scroll->setGeometry({0, kSheetHeaderHeight, rect.width, bodyH});
    m_grid->requestLayout();

    m_emptyTitle->setColor(theme.text);
    m_emptyHint->setColor(theme.text.withAlpha(0.62));
    const ui::SizeF et = m_emptyTitle->sizeHint();
    const double ehW = std::min(std::max(120.0, rect.width - 48.0), std::ceil(m_emptyHint->sizeHint().width));
    const double ehH = m_emptyHint->heightForWidth(ehW);
    const ui::SizeF ea = m_emptyAdd->sizeHint();
    const double stackH = et.height + 6.0 + ehH + 16.0 + 28.0;
    double ey = kSheetHeaderHeight + centeredStart(bodyH, stackH);
    m_emptyTitle->setGeometry({centeredStart(rect.width, std::min(et.width, rect.width - 32.0)), ey,
                               std::min(et.width, rect.width - 32.0), et.height});
    ey += et.height + 6.0;
    m_emptyHint->setGeometry({centeredStart(rect.width, ehW), ey, ehW, ehH});
    ey += ehH + 16.0;
    m_emptyAdd->setGeometry({centeredStart(rect.width, std::ceil(ea.width)), ey, std::ceil(ea.width), 28.0});
}

void GalleryDrawer::paint(ui::Painter& painter)
{
    if (m_reveal <= 0.001)
        return;
    painter.fillRect(localRect(), ui::Color {0, 0, 0, 255}.withAlpha(0.22 * m_reveal));
}

void GalleryDrawer::pointerPress(const ui::PointerEvent& event)
{
    if (event.button != ui::MouseButton::Left)
        return;
    // Tap above the sheet scrim closes the gallery.
    if (event.position.y < m_sheet->geometry().y)
        m_scrimPressed = true;
}

void GalleryDrawer::pointerRelease(const ui::PointerEvent& event)
{
    if (!m_scrimPressed)
        return;
    m_scrimPressed = false;
    if (event.position.y < m_sheet->geometry().y && onCloseRequested)
        onCloseRequested();
}
