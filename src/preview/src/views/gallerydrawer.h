// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "base/thread_pool.h"
#include "ui/raster_image.h"
#include "ui/scroll_view.h"
#include "ui/view.h"

#include <functional>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace cutefish::ui {
class DialogButton;
class Label;
}

class RoundButton;

// Centered pill handle at the bottom edge of the window: tap to open the
// Gallery drawer, or swipe/drag upward to pull it open interactively.
class GalleryHandle : public cutefish::ui::View
{
public:
    static constexpr double kHeight = 18.0;
    static constexpr double kMaxWidth = 108.0;

    GalleryHandle();

    void setItemCount(size_t count);
    void retranslate();
    bool acceptsPointer() const override { return true; }

    std::function<void()> onClicked;
    std::function<void(double deltaY)> onDragMoved;
    std::function<void(double totalDy)> onDragEnded;

protected:
    void layout() override;
    void paint(cutefish::ui::Painter& painter) override;
    void pointerEnter() override;
    void pointerLeave() override;
    void pointerPress(const cutefish::ui::PointerEvent& event) override;
    void pointerMove(const cutefish::ui::PointerEvent& event) override;
    void pointerRelease(const cutefish::ui::PointerEvent& event) override;

private:
    cutefish::ui::Label* m_label = nullptr;
    size_t m_count = 0;
    bool m_hovered = false;
    bool m_pressed = false;
    bool m_dragged = false;
    double m_pressWindowY = 0;
    double m_lastWindowY = 0;
};

// Swipe-up Gallery Drawer holding mixed files (PDF, DOC/DOCX, PPT/PPTX,
// Python/C/C++/C#/Code, Videos, Images). Supports adding files, removing items,
// drag-to-close on the sheet bar, and tapping any card to view it in place.
class GalleryDrawer : public cutefish::ui::View
{
public:
    explicit GalleryDrawer(double headerHeight);
    ~GalleryDrawer() override;

    void setItems(const std::vector<std::string>& paths);
    void setCurrentPath(const std::string& path);
    void setReveal(double reveal);
    double reveal() const { return m_reveal; }
    double sheetHeight() const;
    void retranslate();

    bool acceptsPointer() const override { return m_reveal > 0.01; }

    std::function<void(const std::string& path)> onItemActivated;
    std::function<void(const std::string& path)> onItemRemoved;
    std::function<void()> onAddRequested;
    std::function<void()> onClearRequested;
    std::function<void()> onCloseRequested;
    std::function<void(double deltaY)> onSheetDragMoved;
    std::function<void(double totalDy)> onSheetDragEnded;

protected:
    void layout() override;
    void paint(cutefish::ui::Painter& painter) override;
    void pointerPress(const cutefish::ui::PointerEvent& event) override;
    void pointerRelease(const cutefish::ui::PointerEvent& event) override;

private:
    class Card;
    class Grid;
    class Sheet;
    class SheetBar;

    struct CodeSnippet
    {
        std::string languageId;
        std::vector<std::string> lines;
    };

    void requestPreviewFor(const std::string& path);
    void updateCardVisuals();

    double m_headerHeight = 40.0;
    double m_reveal = 0.0;
    std::vector<std::string> m_paths;
    std::string m_currentPath;

    Sheet* m_sheet = nullptr;
    SheetBar* m_bar = nullptr;
    cutefish::ui::Label* m_title = nullptr;
    cutefish::ui::DialogButton* m_addButton = nullptr;
    cutefish::ui::DialogButton* m_clearButton = nullptr;
    RoundButton* m_closeButton = nullptr;
    cutefish::ui::ScrollView* m_scroll = nullptr;
    Grid* m_grid = nullptr;
    std::vector<Card*> m_cards;
    cutefish::ui::Label* m_emptyTitle = nullptr;
    cutefish::ui::Label* m_emptyHint = nullptr;
    cutefish::ui::DialogButton* m_emptyAdd = nullptr;

    std::unordered_map<std::string, cutefish::ui::RasterImage> m_pdfThumbs;
    std::unordered_map<std::string, CodeSnippet> m_codeSnippets;
    std::unordered_map<std::string, cutefish::base::Job> m_jobs;
    bool m_scrimPressed = false;
};
