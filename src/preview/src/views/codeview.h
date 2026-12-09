// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "syntax.h"

#include "ui/geometry.h"
#include "ui/scroll_view.h"
#include "ui/text_layout.h"

#include <functional>
#include <list>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace cutefish::ui {
class Animation;
class GestureEvent;
class PointerEvent;
class ScrollEvent;
}

// A read-only source code / plain text viewer on top of ScrollView.
// Highlights Python, C, C++, C#, Java, JS/TS, Rust, Go, PHP, SQL, HTML,
// JSON, YAML, Shell, Markdown and more. Supports touchscreen 1-finger panning,
// 2-finger pinch-to-zoom anchored at the fingers' midpoint, Ctrl+wheel zoom,
// line numbers, text selection, copy, and search highlighting.
class CodeView : public cutefish::ui::ScrollView
{
public:
    static constexpr double kMinZoom = 0.4;
    static constexpr double kMaxZoom = 5.0;
    static constexpr double kCodePadding = 12.0;

    struct Position
    {
        int line = 0;
        size_t column = 0;

        auto operator<=>(const Position&) const = default;
    };

    struct Match
    {
        int line = 0;
        size_t start = 0;
        size_t length = 0;
    };

    struct ParsedLine
    {
        std::string text;
        std::vector<SyntaxSpan> spans;
    };

    struct DocumentData
    {
        std::string path;
        std::string languageId;
        std::string languageName;
        std::vector<ParsedLine> lines;
        size_t maxLineChars = 1;
        bool valid = true;
    };

    // Parses and highlights `rawText` for `filePath` (safe to call on a worker thread).
    static DocumentData parse(std::string rawText, const std::string& filePath);

    CodeView();
    ~CodeView() override;

    CodeView(const CodeView&) = delete;
    CodeView& operator=(const CodeView&) = delete;

    void setDocument(DocumentData data);
    void setText(std::string text, const std::string& fileName = {});
    void clear();

    bool isEmpty() const { return m_doc.lines.empty(); }
    int lineCount() const { return int(m_doc.lines.size()); }
    const std::string& languageId() const { return m_doc.languageId; }
    const std::string& languageName() const { return m_doc.languageName; }
    std::string fullText() const;

    void setTopInset(double inset);
    double topInset() const { return m_topInset; }

    double zoom() const { return m_zoom; }
    void zoomBy(double factor, cutefish::ui::PointF at, bool animate);
    void zoomTo(double target, cutefish::ui::PointF at, bool animate);
    void zoomIn() { zoomBy(1.25, center(), true); }
    void zoomOut() { zoomBy(0.8, center(), true); }
    void zoomToFit() { zoomTo(1.0, center(), true); }
    void zoomToActualSize() { zoomTo(1.0, center(), true); }
    cutefish::ui::PointF center() const
    {
        return {geometry().width / 2, m_topInset + (geometry().height - m_topInset) / 2};
    }

    bool hasSelection() const { return m_anchor != m_focus; }
    void selectAll();
    void clearSelection();
    void copy();
    std::string selectedText() const;

    void setSearch(const std::string& query);
    const std::string& searchText() const { return m_query; }
    int matchCount() const { return int(m_matches.size()); }
    int currentMatch() const { return m_currentMatch; }
    void findNext(bool backwards);

    std::function<void()> onSelectionChanged;
    std::function<void()> onSearchChanged;
    std::function<void(cutefish::ui::PointF windowPosition)> onContextMenuRequested;

protected:
    void layout() override;
    bool scroll(const cutefish::ui::ScrollEvent& event) override;
    bool gesture(const cutefish::ui::GestureEvent& event) override;
    void hoverMove(const cutefish::ui::PointerEvent& event) override;

private:
    class Canvas;

    struct CachedLayout
    {
        int line = 0;
        cutefish::ui::TextLayout layout;
    };

    cutefish::ui::FontSpec fontForZoom(double zoom) const;
    void updateMetrics();
    double gutterWidth() const;
    double contentWidth() const;
    double contentHeight() const;
    void setZoom(double zoom);
    cutefish::ui::TextLayout* layoutForLine(int line);
    void invalidateLayouts();
    Position positionAt(cutefish::ui::PointF contentPos);
    void setSelection(Position anchor, Position focus);
    void scrollToMatch();

    Canvas* m_canvas = nullptr;
    DocumentData m_doc;
    double m_topInset = 0;
    double m_zoom = 1.0;
    double m_pinchScale = 1.0;
    double m_lineHeight = 20.0;
    double m_charWidth = 8.4;
    double m_gutterWidth = 44.0;
    double m_lastScale = 1.0;
    bool m_lastDarkMode = false;
    std::string m_lastFontFamily;

    cutefish::ui::PointF m_pointer;
    bool m_anchored = false;
    cutefish::ui::PointF m_anchorView;
    double m_anchorLine = 0;
    double m_anchorColPx = 0;
    double m_animationFrom = 1.0;
    double m_animationTo = 1.0;
    std::unique_ptr<cutefish::ui::Animation> m_animation;

    std::list<CachedLayout> m_cache;
    std::unordered_map<int, std::list<CachedLayout>::iterator> m_cacheIndex;

    Position m_anchor;
    Position m_focus;
    std::string m_query;
    std::vector<Match> m_matches;
    int m_currentMatch = -1;
};
