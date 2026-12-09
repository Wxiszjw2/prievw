// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "previewwindow.h"

#include "ui/file_drop_area.h"
#include "ui/view.h"

#include <functional>

namespace cutefish::ui {
class HeaderBackdrop;
class HeaderButton;
class HeaderButtonGroup;
class Label;
class SidebarDivider;
class WindowHeader;
}

class CodePage;
class GalleryDrawer;
class GalleryHandle;
class ResizeGrip;
class VideoPage;
class WelcomePage;

// The header. In full screen it has a strip of its own, the window's colour
// with a hairline along its bottom, to stay readable over the image; else
// the content's header backdrop lies under it.
class PreviewWindow::HeaderBar : public cutefish::ui::View
{
public:
    explicit HeaderBar(double height);

    cutefish::ui::WindowHeader* header;
    // Where the content starts, past the sidebar.
    double contentLeft = 0;
    bool strip = false;
    bool translucentStrip = false;

protected:
    void layout() override;
    void paint(cutefish::ui::Painter& painter) override;
};

// The header's own part: the sidebar toggle after the window buttons, the
// arrows with the place in the sequence and the file name from the
// sidebar's edge, the zoom & floating tools at the end.
class PreviewWindow::HeaderRow : public cutefish::ui::View
{
public:
    explicit HeaderRow(PreviewWindow& owner, cutefish::ui::WindowHeader* header);

    // Each plate shows while one of its buttons does.
    void updateGroups();
    void setCompact(bool compact);

    cutefish::ui::HeaderButtonGroup* sidebarGroup;
    cutefish::ui::HeaderButton* sidebar;
    cutefish::ui::HeaderButtonGroup* arrows;
    cutefish::ui::HeaderButton* previous;
    cutefish::ui::HeaderButton* next;
    cutefish::ui::Label* position;
    cutefish::ui::Label* title;
    // "Page 5 of 120", shown while showsPage is set and it fits.
    cutefish::ui::Label* page;
    bool showsPage = false;
    bool wantsZoom = false;
    bool wantsRotate = false;
    bool wantsSearch = false;
    bool compact = false;
    cutefish::ui::HeaderButtonGroup* tools;
    cutefish::ui::HeaderButton* zoomOut;
    cutefish::ui::HeaderButton* zoomIn;
    cutefish::ui::HeaderButton* rotate;
    cutefish::ui::HeaderButton* search;
    cutefish::ui::HeaderButton* gallery;
    cutefish::ui::HeaderButton* pin;
    cutefish::ui::HeaderButton* opacity;
    double sidebarWidth = 0;
    // Off in full screen, where the window buttons hide.
    bool windowButtons = true;

protected:
    void layout() override;

private:
    static cutefish::ui::HeaderButton* addButton(cutefish::ui::HeaderButtonGroup* group, const char* glyph,
                                                 std::function<void()> action, double glyphSize = 16);
    static void place(cutefish::ui::HeaderButtonGroup* group, double x, double y);

    cutefish::ui::WindowHeader* m_header;
};

// The window's content: the sidebar down the left edge, the page beside it
// under the header, the swipe-up Gallery drawer & handle at the bottom, and
// a corner resize grip for touch/mouse resizing.
class PreviewWindow::Root : public cutefish::ui::FileDropArea
{
public:
    explicit Root(PreviewWindow& owner);

    // As wide as asked, within what leaves the content its width at the
    // window's minimum size.
    double sidebarWidth() const;
    // Where the content starts: as much of the sidebar as has slid in.
    double contentLeft() const;

    Sidebar* sidebar;
    ImagePage* image;
    PdfPage* pdf;
    CodePage* code;
    VideoPage* video;
    WelcomePage* welcome;
    cutefish::ui::HeaderBackdrop* imageBackdrop;
    cutefish::ui::HeaderBackdrop* pdfBackdrop;
    cutefish::ui::HeaderBackdrop* codeBackdrop;
    HeaderBar* bar;
    HeaderRow* row;
    cutefish::ui::SidebarDivider* divider;
    GalleryHandle* galleryHandle;
    GalleryDrawer* gallery;
    ResizeGrip* resizeGrip;

protected:
    void layout() override;
    void paint(cutefish::ui::Painter& painter) override;
    void hoverMove(const cutefish::ui::PointerEvent& event) override;
    bool scroll(const cutefish::ui::ScrollEvent& event) override;

private:
    PreviewWindow& m_owner;
    cutefish::ui::PointF m_lastHover {-1, -1};
};
