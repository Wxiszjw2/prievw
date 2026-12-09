// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#include "previewroot.h"
#include "application.h"
#include "codepage.h"
#include "codeview.h"
#include "gallerydrawer.h"
#include "imagepage.h"
#include "pdfpage.h"
#include "pdfview.h"
#include "sidebar.h"
#include "videopage.h"
#include "welcomepage.h"

#include "base/url.h"
#include "ui/cell_layout.h"
#include "ui/color_provider.h"
#include "ui/header_backdrop.h"
#include "ui/header_button.h"
#include "ui/header_button_group.h"
#include "ui/label.h"
#include "ui/painter.h"
#include "ui/sidebar_divider.h"
#include "ui/theme.h"
#include "ui/window.h"
#include "ui/window_controls.h"
#include "ui/window_header.h"

#include <algorithm>
#include <cmath>
#include <optional>
#include <utility>

using namespace cutefish;
using ui::rounding::centeredStart;

// The header's spacing: the window buttons' inset from the window's edge,
// used at both ends and past the sidebar's edge; one gap between neighbouring
// groups, text included; a smaller one between the texts of one run.
static constexpr double kHeaderInset = 9;
static constexpr double kGroupGap = 12;
static constexpr double kTextGap = 8;
// What the content keeps beside a shown sidebar at the window's minimum size,
// as in Files: the sidebar grows only as the window does.
static constexpr double kMinimumContentWidthBesideSidebar =
        PreviewWindow::kMinimumContentWidth - Sidebar::kDefaultWidth;

// Subtle touch-friendly corner resize grip in the bottom-right corner.
class ResizeGrip : public ui::View
{
public:
    static constexpr double kSize = 24.0;

    ResizeGrip()
    {
        setTouchDragControl(true);
        setTracksHover(true);
        setCursorShape(ui::CursorShape::ResizeSouthEast);
    }

    void setFloating(bool floating)
    {
        if (m_floating == floating)
            return;
        m_floating = floating;
        requestPaint();
    }

    bool acceptsPointer() const override { return true; }

protected:
    void paint(ui::Painter& painter) override
    {
        const ui::Theme& theme = ui::Theme::current();
        const double alpha = (m_pressed || m_hovered) ? 0.6 : m_floating ? 0.34 : 0.2;
        const ui::Color color = theme.text.withAlpha(alpha);
        const double w = geometry().width;
        const double h = geometry().height;
        painter.drawLine({w - 13, h - 4}, {w - 4, h - 13}, color, 1.4);
        painter.drawLine({w - 8, h - 4}, {w - 4, h - 8}, color, 1.4);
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
        if (event.button != ui::MouseButton::Left || !window())
            return;
        m_pressed = true;
        m_startWinPos = mapToWindow(event.position);
        m_startSize = window()->size();
        window()->setResizeAroundCenter(false);
        requestPaint();
    }

    void pointerMove(const ui::PointerEvent& event) override
    {
        if (!m_pressed || !window())
            return;
        const ui::PointF winPos = mapToWindow(event.position);
        const double dx = winPos.x - m_startWinPos.x;
        const double dy = winPos.y - m_startWinPos.y;
        const double newW = std::max(PreviewWindow::kInteractiveMinimumWidth, m_startSize.width + dx);
        const double newH = std::max(PreviewWindow::kInteractiveMinimumHeight, m_startSize.height + dy);
        window()->resize({newW, newH});
    }

    void pointerRelease(const ui::PointerEvent&) override
    {
        if (!m_pressed)
            return;
        m_pressed = false;
        if (window())
            window()->setResizeAroundCenter(true);
        requestPaint();
    }

private:
    bool m_floating = false;
    bool m_hovered = false;
    bool m_pressed = false;
    ui::PointF m_startWinPos;
    ui::SizeF m_startSize;
};

PreviewWindow::HeaderBar::HeaderBar(double height)
{
    header = addChild<ui::WindowHeader>(height);
    header->setButtonMargin(4);
    header->setButtonsCentered(true);
    header->setContentUnderButtons(true);
}

void PreviewWindow::HeaderBar::layout()
{
    header->setGeometry(localRect());
}

void PreviewWindow::HeaderBar::paint(ui::Painter& painter)
{
    if (!strip && !translucentStrip)
        return;
    const ui::RectF rect = localRect();
    const ui::Color bg = strip ? ui::Theme::current().background
                               : ui::Theme::current().background.withAlpha(0.84);
    painter.fillRect({contentLeft, 0, rect.width - contentLeft, rect.height}, bg);
    const double line = 1 / painter.scale();
    painter.drawRoundedRect({contentLeft, rect.height - line, rect.width - contentLeft, line}, {0},
                            ui::color(ui::ColorId::HeaderSeparator));
}

PreviewWindow::HeaderRow::HeaderRow(PreviewWindow& owner, ui::WindowHeader* header)
    : m_header(header)
{
    sidebarGroup = addChild<ui::HeaderButtonGroup>();
    // The toolkit's sidebar glyph is drawn on 24 pixels with a one-pixel line.
    sidebar = addButton(sidebarGroup, "sidebar", [&owner] { owner.toggleSidebar(); }, 24);
    arrows = addChild<ui::HeaderButtonGroup>();
    previous = addButton(arrows, "chevron-left", [&owner] { owner.step(-1); });
    next = addButton(arrows, "chevron-right", [&owner] { owner.step(1); });
    position = addChild<ui::Label>();
    title = addChild<ui::Label>();
    title->setWeight(700);
    title->setElide(ui::Label::Elide::Middle);
    page = addChild<ui::Label>();
    page->setVisible(false);
    tools = addChild<ui::HeaderButtonGroup>();
    zoomOut = addButton(tools, "zoom-out", [&owner] { owner.zoomOut(); });
    zoomIn = addButton(tools, "zoom-in", [&owner] { owner.zoomIn(); });
    rotate = addButton(tools, "rotate-left", [&owner] { owner.rotate(-1); });
    search = addButton(tools, "search", [&owner] { owner.showFind(); });
    gallery = addButton(tools, "gallery", [&owner] { owner.toggleGallery(); });
    pin = addButton(tools, "pin", [&owner] { owner.toggleFloating(); });
    opacity = addButton(tools, "opacity", [&owner] { owner.toggleFloatingPanel(); });
}

void PreviewWindow::HeaderRow::updateGroups()
{
    zoomOut->setVisible(wantsZoom && !compact);
    zoomIn->setVisible(wantsZoom && !compact);
    rotate->setVisible(wantsRotate && !compact);
    search->setVisible(wantsSearch && !compact);
    for (ui::HeaderButtonGroup* group : {sidebarGroup, arrows, tools})
        group->setVisible(group->sizeHint().width > 0);
}

void PreviewWindow::HeaderRow::setCompact(bool isCompact)
{
    if (compact == isCompact)
        return;
    compact = isCompact;
    updateGroups();
    requestLayout();
}

void PreviewWindow::HeaderRow::layout()
{
    const double height = geometry().height;
    const double scale = window() ? window()->scale() : 1;
    // On whole device pixels, so equal gaps come out equal.
    const auto snap = [scale](double value) { return std::round(value * scale) / scale; };
    // A plate is drawn on whole device pixels, its width rounded down.
    const auto plateWidth = [scale](const ui::HeaderButtonGroup* plate) {
        return std::floor(plate->sizeHint().width * scale) / scale;
    };
    const double top = centeredStart(height, ui::HeaderButtonGroup::kSegment);
    // The capitals centred on the buttons, as Settings' title is.
    const auto textTop = [height, scale](const ui::Label* label) {
        return std::round((height / 2 - label->capCenter()) * scale) / scale;
    };
    double x = kHeaderInset;
    if (windowButtons) {
        x = m_header->leadingInset() - ui::window_controls::kSpacing + kGroupGap;
    }
    if (sidebarGroup->isVisible()) {
        place(sidebarGroup, snap(x), top);
        x = sidebarGroup->geometry().x + plateWidth(sidebarGroup) + kGroupGap;
    }
    // From the sidebar's edge as the Files header's buttons are.
    x = snap(std::max(x, sidebarWidth + kHeaderInset));
    if (arrows->isVisible()) {
        place(arrows, x, top);
        x = snap(x + plateWidth(arrows) + kGroupGap);
    }
    // The window shows only whole device pixels of a fractional width.
    double right = (std::floor(geometry().width * scale) - std::round(kHeaderInset * scale)) / scale;
    if (tools->isVisible()) {
        right = snap(right - plateWidth(tools));
        place(tools, right, top);
        right -= kGroupGap;
    }
    if (position->isVisible()) {
        const ui::SizeF hint = position->sizeHint();
        position->setColor(ui::ColorId::Text);
        const double width = std::ceil(hint.width);
        if (x + width <= right) {
            position->setGeometry({x, textTop(position), width, hint.height});
            x = snap(x + width + kTextGap);
        } else {
            position->setGeometry({0, 0, 0, 0});
        }
    }
    const ui::SizeF hint = title->sizeHint();
    title->setColor(ui::ColorId::Text);
    if (showsPage) {
        // In line with the page's left edge at fit.
        if (sidebarWidth > 0)
            x = std::max(x, snap(sidebarWidth + PdfView::kMargin));
        // The page text stays whole while it fits; the name takes the rest.
        const double available = std::max(0.0, right - x);
        const ui::SizeF pageHint = page->sizeHint();
        const double pageWidth = std::ceil(pageHint.width);
        page->setVisible(pageWidth <= available);
        const double nameWidth = page->isVisible() ? std::max(0.0, available - kTextGap - pageWidth)
                                                   : available;
        const double y = textTop(title);
        title->setGeometry({x, y, std::min(nameWidth, std::ceil(hint.width)), hint.height});
        if (page->isVisible()) {
            const std::optional<ui::Label::LineGeometry> line = title->lineGeometry(0);
            const double nameEnd = x + std::ceil(line ? line->width : 0);
            page->setColor(ui::ColorId::DisabledText);
            page->setGeometry({nameEnd + kTextGap, y, pageWidth, pageHint.height});
        }
        return;
    }
    page->setVisible(false);
    title->setGeometry({x, textTop(title), std::max(0.0, right - x), hint.height});
}

ui::HeaderButton* PreviewWindow::HeaderRow::addButton(ui::HeaderButtonGroup* group, const char* glyph,
                                                      std::function<void()> action, double glyphSize)
{
    ui::HeaderButton* button = group->addButton(glyph, glyphSize);
    button->onClicked = std::move(action);
    return button;
}

void PreviewWindow::HeaderRow::place(ui::HeaderButtonGroup* group, double x, double y)
{
    const ui::SizeF size = group->sizeHint();
    group->setGeometry({x, y, size.width, size.height});
}

PreviewWindow::Root::Root(PreviewWindow& owner)
    : m_owner(owner)
{
    setTracksHover(true);
    sidebar = addChild<Sidebar>(kHeaderHeight);
    image = addChild<ImagePage>();
    pdf = addChild<PdfPage>();
    code = addChild<CodePage>();
    video = addChild<VideoPage>();
    welcome = addChild<WelcomePage>();
    // Over the content, under the header.
    imageBackdrop = addChild<ui::HeaderBackdrop>(image->viewer());
    pdfBackdrop = addChild<ui::HeaderBackdrop>(pdf->view());
    codeBackdrop = addChild<ui::HeaderBackdrop>(code->view());
    bar = addChild<HeaderBar>(kHeaderHeight);
    row = bar->header->setContent<HeaderRow>(owner, bar->header);
    divider = addChild<ui::SidebarDivider>(Sidebar::kMinimumWidth, Sidebar::kMaximumWidth, Sidebar::kDefaultWidth);
    divider->setName("sidebarDivider");
    divider->onResized = [this](double width) {
        m_owner.m_sidebarWidth = width;
        sidebar->setResizing(true);
        requestLayout();
    };
    divider->onFinished = [this](double width) {
        m_owner.m_sidebarWidth = width;
        sidebar->setResizing(false);
        m_owner.m_application.settings().setSidebarWidth(width);
        requestLayout();
    };

    galleryHandle = addChild<GalleryHandle>();
    galleryHandle->setName("galleryHandle");
    galleryHandle->onClicked = [this] { m_owner.toggleGallery(); };
    galleryHandle->onDragMoved = [this](double dy) { m_owner.dragGalleryBy(-dy); };
    galleryHandle->onDragEnded = [this](double) { m_owner.finishGalleryDrag(); };

    gallery = addChild<GalleryDrawer>(kHeaderHeight);
    gallery->setName("galleryDrawer");
    gallery->onItemActivated = [this](const std::string& path) { m_owner.openFromGallery(path); };
    gallery->onItemRemoved = [this](const std::string& path) {
        m_owner.m_application.settings().removeGalleryFile(path);
    };
    gallery->onAddRequested = [this] { m_owner.openGalleryAddDialog(); };
    gallery->onClearRequested = [this] { m_owner.m_application.settings().clearGalleryFiles(); };
    gallery->onCloseRequested = [this] { m_owner.setGalleryOpen(false); };
    gallery->onSheetDragMoved = [this](double dy) { m_owner.dragGalleryBy(-dy); };
    gallery->onSheetDragEnded = [this](double) { m_owner.finishGalleryDrag(); };

    resizeGrip = addChild<ResizeGrip>();
    resizeGrip->setName("resizeGrip");

    // Capture bottom-to-top touchscreen swipes starting from the bottom edge.
    setTouchScrollPredicate([this](double totalDx, double totalDy) {
        return !m_owner.isWelcome() && !m_owner.galleryOpen() && m_owner.m_bottomEdgeTouch && totalDy < -8.0
                && std::abs(totalDy) >= std::abs(totalDx);
    });

    auto yieldBottomSwipe = [this](double totalDx, double totalDy) {
        return !m_owner.isWelcome() && !m_owner.galleryOpen() && m_owner.m_bottomEdgeTouch && totalDy < 0
                && std::abs(totalDy) > std::abs(totalDx);
    };
    image->viewer()->shouldYieldTouchScroll = yieldBottomSwipe;
    pdf->view()->setTouchScrollPredicate([this, yieldBottomSwipe](double dx, double dy) {
        if (yieldBottomSwipe(dx, dy))
            return false;
        const ui::SizeF cs = pdf->view()->contentSize();
        const ui::SizeF vp = pdf->view()->geometry().size();
        const bool canH = cs.width > vp.width;
        const bool canV = cs.height > vp.height;
        if (!canH && !canV)
            return false;
        return (canH && canV) || (canV && std::abs(dy) >= std::abs(dx)) || (canH && std::abs(dx) >= std::abs(dy));
    });
    code->view()->setTouchScrollPredicate([this, yieldBottomSwipe](double dx, double dy) {
        if (yieldBottomSwipe(dx, dy))
            return false;
        const ui::SizeF cs = code->view()->contentSize();
        const ui::SizeF vp = code->view()->geometry().size();
        const bool canH = cs.width > vp.width;
        const bool canV = cs.height > vp.height;
        if (!canH && !canV)
            return false;
        return (canH && canV) || (canV && std::abs(dy) >= std::abs(dx)) || (canH && std::abs(dx) >= std::abs(dy));
    });
    welcome->setTouchScrollPredicate([this, yieldBottomSwipe](double dx, double dy) {
        if (yieldBottomSwipe(dx, dy))
            return false;
        const ui::SizeF cs = welcome->contentSize();
        const ui::SizeF vp = welcome->geometry().size();
        return cs.height > vp.height && std::abs(dy) >= std::abs(dx);
    });

    filter = [](const std::string& url) { return base::url::isLocalFile(url); };
    onDropped = [this](const std::vector<std::string>& urls) {
        std::vector<std::string> paths;
        for (const std::string& url : urls)
            paths.push_back(base::url::toLocalFile(url).value_or(std::string()));
        if (m_owner.galleryOpen()) {
            m_owner.m_application.settings().addGalleryFiles(paths);
            if (m_owner.isWelcome() && !paths.empty())
                m_owner.openFromGallery(paths.front());
        } else {
            m_owner.m_application.settings().addGalleryFiles(paths);
            m_owner.m_application.open(paths);
        }
    };
}

double PreviewWindow::Root::sidebarWidth() const
{
    const double widest = std::max(Sidebar::kMinimumWidth,
                                   std::min(Sidebar::kMaximumWidth,
                                            geometry().width - kMinimumContentWidthBesideSidebar));
    return std::min(m_owner.m_sidebarWidth, widest);
}

double PreviewWindow::Root::contentLeft() const
{
    return sidebar->isVisible() ? sidebarWidth() * m_owner.m_sidebarReveal : 0;
}

void PreviewWindow::Root::layout()
{
    const ui::RectF rect = localRect();
    sidebar->setVisible(m_owner.m_sidebarReveal > 0 && !m_owner.isWelcome()
                        && m_owner.kind() != DocumentKind::Code && m_owner.kind() != DocumentKind::Video);
    const bool pdfShown = !m_owner.isWelcome() && m_owner.kind() == DocumentKind::Pdf;
    const bool codeShown = !m_owner.isWelcome() && m_owner.kind() == DocumentKind::Code;
    const bool videoShown = !m_owner.isWelcome() && m_owner.kind() == DocumentKind::Video;
    const bool imageShown = !m_owner.isWelcome() && m_owner.kind() == DocumentKind::Image;
    image->setVisible(imageShown);
    pdf->setVisible(pdfShown);
    code->setVisible(codeShown);
    video->setVisible(videoShown);
    welcome->setVisible(m_owner.isWelcome());
    const double sidebarWidth = this->sidebarWidth();
    const double left = contentLeft();
    const bool fullScreen = m_owner.isFullScreen();
    // The content runs under the header and rests below it.
    const double inset = fullScreen ? 0 : kHeaderHeight;
    sidebar->setGeometry({left - sidebarWidth, 0, sidebarWidth, rect.height});
    divider->setVisible(sidebar->isVisible() && m_owner.m_sidebarReveal == 1);
    divider->setSidebarWidth(left);
    divider->setGeometry({left - ui::SidebarDivider::kWidth / 2, 0, ui::SidebarDivider::kWidth, rect.height});
    const double width = std::max(0.0, rect.width - left);
    const ui::RectF content {left, 0, width, rect.height};
    image->setTopInset(inset);
    image->setGeometry(content);
    pdf->setTopInset(inset);
    pdf->view()->setPageShadows(!fullScreen);
    pdf->setGeometry(content);
    code->setTopInset(inset);
    code->setGeometry(content);
    video->setTopInset(inset);
    video->setBottomInset(fullScreen ? 18.0 : GalleryHandle::kHeight + 6.0);
    video->setGeometry(content);
    welcome->setGeometry({left, kHeaderHeight, width, std::max(0.0, rect.height - kHeaderHeight)});
    imageBackdrop->setVisible(!fullScreen && imageShown);
    pdfBackdrop->setVisible(!fullScreen && pdfShown);
    codeBackdrop->setVisible(!fullScreen && codeShown);
    imageBackdrop->setGeometry({left, 0, width, kHeaderHeight});
    pdfBackdrop->setGeometry({left, 0, width, kHeaderHeight});
    codeBackdrop->setGeometry({left, 0, width, kHeaderHeight});

    const bool galleryEnabled = !m_owner.isWelcome();
    const double handleW = std::min(GalleryHandle::kMaxWidth, std::max(64.0, width - 72.0));
    const double handleY = rect.height - GalleryHandle::kHeight - 2.0
            + m_owner.m_galleryReveal * (GalleryHandle::kHeight + 12.0);
    galleryHandle->setVisible(galleryEnabled && m_owner.m_galleryReveal < 0.35
                              && (!fullScreen || m_owner.chromeOpacity() > 0.1));
    galleryHandle->setGeometry({left + centeredStart(width, handleW), handleY, handleW, GalleryHandle::kHeight});

    gallery->setGeometry(rect);
    gallery->setReveal(galleryEnabled ? m_owner.m_galleryReveal : 0.0);

    resizeGrip->setVisible(!fullScreen && m_owner.m_galleryReveal < 0.05);
    resizeGrip->setFloating(m_owner.isFloating());
    resizeGrip->setGeometry({rect.width - ResizeGrip::kSize, rect.height - ResizeGrip::kSize,
                             ResizeGrip::kSize, ResizeGrip::kSize});

    bar->strip = fullScreen;
    bar->translucentStrip = !fullScreen && videoShown;
    bar->requestPaint();
    bar->contentLeft = left;
    bar->setGeometry({0, 0, rect.width, kHeaderHeight});
    row->sidebarWidth = left;
    row->windowButtons = !fullScreen;
    row->setCompact(rect.width > 0 && rect.width < 360.0);
    row->requestLayout();
    if (window())
        window()->setBackgroundBlur(rect, ui::Theme::current().windowRadius);
}

void PreviewWindow::Root::paint(ui::Painter& painter)
{
    if (!m_owner.isWelcome() && m_owner.kind() == DocumentKind::Video) {
        if (!m_owner.videoUsesSurface())
            painter.fillRect(localRect(), ui::Color {0, 0, 0, 255});
        return;
    }
    const double left = contentLeft();
    const ui::RectF rect = localRect();
    painter.fillRect({left, 0, rect.width - left, rect.height},
                     m_owner.isFullScreen() ? ui::Color {0, 0, 0, 255} : ui::Theme::current().background);
}

void PreviewWindow::Root::hoverMove(const ui::PointerEvent& event)
{
    // Surface changes resend motion at the same spot; that is not activity.
    const ui::PointF position = mapToWindow(event.position);
    if (position.x == m_lastHover.x && position.y == m_lastHover.y)
        return;
    m_lastHover = position;
    m_owner.poke();
}

bool PreviewWindow::Root::scroll(const ui::ScrollEvent& event)
{
    if (!event.precise || !m_owner.m_bottomEdgeTouch)
        return false;
    if (event.stop) {
        m_owner.m_bottomEdgeTouch = false;
        m_owner.finishGalleryDrag();
        return true;
    }
    // In ScrollEvent from Window::handleTouchMotion, dragging UP produces positive deltaY.
    m_owner.dragGalleryBy(event.deltaY);
    return true;
}
