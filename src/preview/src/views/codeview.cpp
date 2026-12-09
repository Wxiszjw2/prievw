// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#include "codeview.h"

#include "base/strings.h"
#include "ui/animation.h"
#include "ui/clipboard.h"
#include "ui/color_provider.h"
#include "ui/painter.h"
#include "ui/scroll_bar.h"
#include "ui/theme.h"
#include "ui/window.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>

using namespace cutefish;
using namespace std::chrono_literals;

static constexpr size_t kMaxCachedLayouts = 400;
static constexpr size_t kMaxShapedCharsPerLine = 4000;
static constexpr double kDragDistance = 3.0;

static std::string toLowerAscii(std::string_view s)
{
    std::string out;
    out.reserve(s.size());
    for (unsigned char c : s)
        out.push_back(char(std::tolower(c)));
    return out;
}

static size_t clampUtf8Start(const std::string& s, size_t maxBytes)
{
    if (s.size() <= maxBytes)
        return s.size();
    size_t pos = maxBytes;
    while (pos > 0 && (static_cast<unsigned char>(s[pos]) & 0xC0) == 0x80)
        --pos;
    return pos;
}

CodeView::DocumentData CodeView::parse(std::string rawText, const std::string& filePath)
{
    DocumentData doc;
    doc.path = filePath;
    size_t firstNl = rawText.find('\n');
    std::string_view firstLine(rawText.data(), firstNl == std::string::npos ? rawText.size() : firstNl);
    if (!firstLine.empty() && firstLine.back() == '\r')
        firstLine.remove_suffix(1);
    doc.languageId = Syntax::detect(filePath, firstLine);
    if (doc.languageId.empty())
        doc.languageId = "text";
    doc.languageName = Syntax::name(doc.languageId);
    const SyntaxLanguage* lang = Syntax::language(doc.languageId);

    size_t offset = 0;
    Syntax::State state = 0;
    while (offset <= rawText.size()) {
        size_t next = rawText.find('\n', offset);
        std::string lineText = next == std::string::npos
                ? rawText.substr(offset)
                : rawText.substr(offset, next - offset);
        if (!lineText.empty() && lineText.back() == '\r')
            lineText.pop_back();
        doc.maxLineChars = std::max(doc.maxLineChars, std::min(lineText.size(), kMaxShapedCharsPerLine));
        ParsedLine parsed;
        parsed.text = std::move(lineText);
        if (lang && parsed.text.size() <= kMaxShapedCharsPerLine * 2)
            state = Syntax::highlight(lang, parsed.text, state, &parsed.spans);
        doc.lines.push_back(std::move(parsed));
        if (next == std::string::npos)
            break;
        offset = next + 1;
    }
    if (doc.lines.empty())
        doc.lines.push_back({});
    return doc;
}

class CodeView::Canvas : public ui::View
{
public:
    explicit Canvas(CodeView* view)
        : m_view(view)
    {
    }

    ui::SizeF sizeHint() const override
    {
        return {m_view->contentWidth(), m_view->contentHeight()};
    }
    double heightForWidth(double) const override { return sizeHint().height; }
    bool acceptsPointer() const override { return true; }

protected:
    void paint(ui::Painter& painter) override;
    void pointerPress(const ui::PointerEvent& event) override;
    void pointerMove(const ui::PointerEvent& event) override;
    void pointerRelease(const ui::PointerEvent& event) override;

private:
    CodeView* m_view;
    bool m_pressed = false;
    bool m_dragged = false;
    bool m_selecting = false;
    ui::PointF m_pressAt;
};

void CodeView::Canvas::paint(ui::Painter& painter)
{
    const ui::Theme& theme = ui::Theme::current();
    const double scale = painter.scale();
    const double linePx = 1.0 / scale;
    const ui::PointF pan = m_view->scrollPosition();
    const ui::SizeF viewport = m_view->geometry().size();
    const double gutterW = m_view->gutterWidth();
    const double lineH = m_view->m_lineHeight;
    const int totalLines = m_view->lineCount();

    const ui::RectF full {pan.x, pan.y, viewport.width, viewport.height};
    painter.fillRect(full, theme.background);

    if (totalLines <= 0)
        return;

    const double topY = pan.y;
    const double bottomY = pan.y + viewport.height;
    const int firstLine = std::clamp(int(std::floor((topY - m_view->m_topInset - kCodePadding) / lineH)),
                                     0, totalLines - 1);
    const int lastLine = std::clamp(int(std::ceil((bottomY - m_view->m_topInset - kCodePadding) / lineH)),
                                    0, totalLines - 1);

    const double codeLeft = gutterW + kCodePadding;
    const Position selStart = std::min(m_view->m_anchor, m_view->m_focus);
    const Position selEnd = std::max(m_view->m_anchor, m_view->m_focus);
    const bool hasSel = selStart != selEnd;
    const ui::Color selColor = ui::Color::rgb(0x0A84FF).withAlpha(theme.darkMode ? 0.35 : 0.25);
    const ui::Color matchColor {255, 200, 0, 95};
    const ui::Color currentMatchColor {255, 152, 0, 150};

    // Draw search matches and selection highlights behind text.
    for (int line = firstLine; line <= lastLine; ++line) {
        const double y = m_view->m_topInset + kCodePadding + line * lineH;
        ui::TextLayout* layout = m_view->layoutForLine(line);
        if (!layout || layout->lineCount() <= 0)
            continue;

        for (size_t mi = 0; mi < m_view->m_matches.size(); ++mi) {
            const Match& m = m_view->m_matches[mi];
            if (m.line != line)
                continue;
            const double x0 = codeLeft + layout->cursorToX(0, m.start);
            const double x1 = codeLeft + layout->cursorToX(0, m.start + m.length);
            if (x1 > x0) {
                painter.fillRect({x0, y, x1 - x0, lineH},
                                 int(mi) == m_view->m_currentMatch ? currentMatchColor : matchColor);
            }
        }

        if (hasSel && line >= selStart.line && line <= selEnd.line) {
            const size_t lineSize = m_view->m_doc.lines[size_t(line)].text.size();
            const size_t from = line == selStart.line ? std::min(selStart.column, lineSize) : 0;
            const size_t to = line == selEnd.line ? std::min(selEnd.column, lineSize) : lineSize;
            const double x0 = codeLeft + layout->cursorToX(0, from);
            double x1 = codeLeft + layout->cursorToX(0, to);
            if (line < selEnd.line)
                x1 = std::max(x1 + m_view->m_charWidth * 0.6, x0 + m_view->m_charWidth * 0.6);
            if (x1 > x0)
                painter.fillRect({x0, y, x1 - x0, lineH}, selColor);
        }

        layout->draw(painter, {codeLeft, y});
    }

    // Sticky line-number gutter on the left.
    const ui::RectF gutterRect {pan.x, pan.y, gutterW, viewport.height};
    const ui::Color gutterBg = theme.darkMode
            ? theme.secondBackground.withAlpha(0.95)
            : theme.secondBackground.withAlpha(0.96);
    painter.fillRect(gutterRect, gutterBg);
    painter.fillRect({pan.x + gutterW - linePx, pan.y, linePx, viewport.height},
                     theme.text.withAlpha(theme.darkMode ? 0.12 : 0.08));

    ui::FontSpec numFont = m_view->fontForZoom(m_view->m_zoom);
    numFont.pointSize = std::max(6.0, numFont.pointSize * 0.88);
    const ui::Color numColor = theme.text.withAlpha(0.45);
    const ui::TextLayoutMode mode = m_view->window()
            ? m_view->window()->textLayoutMode()
            : ui::TextLayoutMode {scale, true};

    for (int line = firstLine; line <= lastLine; ++line) {
        const double y = m_view->m_topInset + kCodePadding + line * lineH;
        ui::TextLayout numLayout(std::to_string(line + 1), numFont, mode.scale, mode.hinted);
        numLayout.setDefaultColor(numColor);
        numLayout.beginLayout();
        numLayout.createLine(std::max(10.0, gutterW - 14.0), {0, 0});
        numLayout.endLayout();
        const double w = numLayout.lineCount() > 0 ? numLayout.lineAt(0).naturalTextWidth : 0;
        const double ascent = numLayout.lineCount() > 0 ? numLayout.lineAt(0).ascent : 0;
        const double codeAscent = m_view->layoutForLine(line) && m_view->layoutForLine(line)->lineCount() > 0
                ? m_view->layoutForLine(line)->lineAt(0).ascent
                : ascent;
        const double dy = std::max(0.0, codeAscent - ascent);
        numLayout.draw(painter, {pan.x + std::max(6.0, gutterW - 10.0 - w), y + dy});
    }
}

void CodeView::Canvas::pointerPress(const ui::PointerEvent& event)
{
    if (event.button == ui::MouseButton::Right) {
        if (m_view->onContextMenuRequested)
            m_view->onContextMenuRequested(mapToWindow(event.position));
        return;
    }
    if (event.button != ui::MouseButton::Left)
        return;
    m_pressed = true;
    m_dragged = false;
    m_pressAt = event.position;
    m_selecting = !(event.device == ui::PointerDevice::TouchScreen && event.clickCount <= 1);
    if (!m_selecting) {
        m_view->clearSelection();
        return;
    }
    const Position pos = m_view->positionAt(event.position);
    if (event.clickCount >= 3 && pos.line >= 0 && pos.line < m_view->lineCount()) {
        const size_t len = m_view->m_doc.lines[size_t(pos.line)].text.size();
        m_view->setSelection({pos.line, 0}, {pos.line, len});
    } else if (event.clickCount == 2 && pos.line >= 0 && pos.line < m_view->lineCount()) {
        const std::string& text = m_view->m_doc.lines[size_t(pos.line)].text;
        size_t first = std::min(pos.column, text.size());
        size_t last = first;
        auto isWord = [](unsigned char c) { return std::isalnum(c) || c == '_' || c >= 0x80; };
        while (first > 0 && isWord(static_cast<unsigned char>(text[first - 1])))
            --first;
        while (last < text.size() && isWord(static_cast<unsigned char>(text[last])))
            ++last;
        m_view->setSelection({pos.line, first}, {pos.line, last});
    } else if ((event.modifiers & ui::ShiftModifier) && m_view->hasSelection()) {
        m_view->setSelection(m_view->m_anchor, pos);
    } else {
        m_view->setSelection(pos, pos);
    }
}

void CodeView::Canvas::pointerMove(const ui::PointerEvent& event)
{
    if (!m_pressed || !m_selecting)
        return;
    const double threshold = event.device == ui::PointerDevice::TouchScreen
            ? std::max(kDragDistance, ui::Window::touchDragSlop() + 2.0)
            : kDragDistance;
    if (std::hypot(event.position.x - m_pressAt.x, event.position.y - m_pressAt.y) > threshold)
        m_dragged = true;
    if (m_dragged)
        m_view->setSelection(m_view->m_anchor, m_view->positionAt(event.position));
}

void CodeView::Canvas::pointerRelease(const ui::PointerEvent&)
{
    m_pressed = false;
}

CodeView::CodeView()
{
    setScrollDirections(true, true);
    setClipsChildren(true);
    setTracksHover(true);
    m_canvas = setContent<Canvas>(this);
    m_canvas->setCursorShape(ui::CursorShape::Text);
    updateMetrics();
}

CodeView::~CodeView() = default;

void CodeView::setDocument(DocumentData data)
{
    m_doc = std::move(data);
    m_anchor = m_focus = {};
    m_query.clear();
    m_matches.clear();
    m_currentMatch = -1;
    m_zoom = 1.0;
    m_anchored = false;
    invalidateLayouts();
    updateMetrics();
    m_canvas->requestLayout();
    requestLayout();
    setScrollPosition({0, 0});
    m_canvas->requestPaint();
}

void CodeView::setText(std::string text, const std::string& fileName)
{
    setDocument(parse(std::move(text), fileName));
}

void CodeView::clear()
{
    m_doc = {};
    m_anchor = m_focus = {};
    m_query.clear();
    m_matches.clear();
    m_currentMatch = -1;
    invalidateLayouts();
    m_canvas->requestLayout();
    requestLayout();
    m_canvas->requestPaint();
}

std::string CodeView::fullText() const
{
    std::string out;
    for (size_t i = 0; i < m_doc.lines.size(); ++i) {
        if (i > 0)
            out.push_back('\n');
        out += m_doc.lines[i].text;
    }
    return out;
}

void CodeView::setTopInset(double inset)
{
    if (inset == m_topInset)
        return;
    m_topInset = inset;
    setVerticalBarPadding(inset + ui::ScrollBar::inset, ui::ScrollBar::inset);
    m_canvas->requestLayout();
    requestLayout();
}

ui::FontSpec CodeView::fontForZoom(double zoom) const
{
    ui::FontSpec spec = ui::systemFixedFont();
    spec.pointSize = std::max(5.0, spec.pointSize * zoom);
    return spec;
}

void CodeView::updateMetrics()
{
    const double scale = window() && window()->scale() > 0 ? window()->scale() : 1.0;
    const bool hinted = window() ? window()->hintedTextLayout() : true;
    const ui::FontSpec spec = fontForZoom(m_zoom);
    const ui::FontMetrics fm(spec, scale, hinted);
    m_lineHeight = std::max(10.0, std::ceil(fm.heightF() + 4.0 * m_zoom));
    const double adv = fm.horizontalAdvanceF("M");
    m_charWidth = adv > 1.0 ? adv : std::max(4.0, spec.pointSize * 0.62);

    const int digits = std::max(2, int(std::to_string(std::max(1, lineCount())).size()));
    m_gutterWidth = std::ceil(digits * m_charWidth * 0.9 + 20.0);
}

double CodeView::gutterWidth() const
{
    return m_gutterWidth;
}

double CodeView::contentWidth() const
{
    const double textWidth = double(m_doc.maxLineChars) * m_charWidth + kCodePadding * 2 + 24.0;
    return std::max(geometry().width, gutterWidth() + textWidth);
}

double CodeView::contentHeight() const
{
    return std::max(geometry().height, m_topInset + kCodePadding * 2 + lineCount() * m_lineHeight);
}

void CodeView::invalidateLayouts()
{
    m_cache.clear();
    m_cacheIndex.clear();
}

ui::TextLayout* CodeView::layoutForLine(int line)
{
    if (line < 0 || line >= lineCount())
        return nullptr;
    if (const auto it = m_cacheIndex.find(line); it != m_cacheIndex.end()) {
        m_cache.splice(m_cache.begin(), m_cache, it->second);
        return &it->second->layout;
    }

    const ui::Theme& theme = ui::Theme::current();
    const double scale = window() && window()->scale() > 0 ? window()->scale() : 1.0;
    const bool hinted = window() ? window()->hintedTextLayout() : true;
    const ui::FontSpec font = fontForZoom(m_zoom);
    const ParsedLine& parsed = m_doc.lines[size_t(line)];

    const size_t limit = clampUtf8Start(parsed.text, kMaxShapedCharsPerLine);
    std::string shownText = limit < parsed.text.size() ? parsed.text.substr(0, limit) : parsed.text;

    ui::TextLayout layout(std::move(shownText), font, scale, hinted);
    layout.setWrap(ui::TextLayout::Wrap::None);
    layout.setDefaultColor(theme.text);
    layout.setTabStopDistance(4.0 * m_charWidth);

    std::vector<ui::TextFormatRange> formats;
    formats.reserve(parsed.spans.size());
    for (const SyntaxSpan& span : parsed.spans) {
        if (size_t(span.start) >= limit)
            continue;
        const size_t len = std::min(size_t(span.length), limit - size_t(span.start));
        if (len == 0)
            continue;
        ui::TextFormatRange range;
        range.start = size_t(span.start);
        range.length = len;
        range.color = Syntax::styleColor(span.style, theme.darkMode);
        range.bold = span.style == SyntaxStyle::Heading || span.style == SyntaxStyle::Strong
                || span.style == SyntaxStyle::Keyword;
        range.italic = span.style == SyntaxStyle::Emphasis || span.style == SyntaxStyle::Comment;
        formats.push_back(range);
    }
    layout.setFormats(std::move(formats));
    layout.beginLayout();
    layout.createLine(1e6, {0, 0});
    layout.endLayout();

    m_cache.push_front({line, std::move(layout)});
    m_cacheIndex[line] = m_cache.begin();
    while (m_cache.size() > kMaxCachedLayouts) {
        m_cacheIndex.erase(m_cache.back().line);
        m_cache.pop_back();
    }
    return &m_cache.front().layout;
}

void CodeView::zoomTo(double target, ui::PointF at, bool animate)
{
    target = std::clamp(target, kMinZoom, kMaxZoom);
    const ui::PointF pan = scrollPosition();
    m_anchorView = at;
    m_anchorLine = std::max(0.0, (pan.y + at.y - m_topInset - kCodePadding) / std::max(1.0, m_lineHeight));
    m_anchorColPx = std::max(0.0, (pan.x + at.x - gutterWidth() - kCodePadding) / std::max(0.1, m_zoom));
    m_anchored = true;

    if (m_animation)
        m_animation->stop();
    if (animate && std::abs(target - m_zoom) > 0.0001 && window()) {
        if (!m_animation) {
            m_animation = std::make_unique<ui::Animation>(window());
            m_animation->setDuration(180ms);
            m_animation->setEasing(ui::Animation::Easing::OutCubic);
            m_animation->onUpdate = [this](double value) {
                setZoom(m_animationFrom + (m_animationTo - m_animationFrom) * value);
            };
        }
        m_animationFrom = m_zoom;
        m_animationTo = target;
        m_animation->start();
    } else {
        setZoom(target);
    }
}

void CodeView::zoomBy(double factor, ui::PointF at, bool animate)
{
    const double base = m_animation && m_animation->isRunning() ? m_animationTo : m_zoom;
    zoomTo(base * factor, at, animate);
}

void CodeView::setZoom(double zoom)
{
    zoom = std::clamp(zoom, kMinZoom, kMaxZoom);
    if (std::abs(zoom - m_zoom) < 1e-6)
        return;
    m_zoom = zoom;
    invalidateLayouts();
    updateMetrics();
    m_canvas->requestLayout();
    ScrollView::layout();
    if (m_anchored) {
        const double x = gutterWidth() + kCodePadding + m_anchorColPx * m_zoom - m_anchorView.x;
        const double y = m_topInset + kCodePadding + m_anchorLine * m_lineHeight - m_anchorView.y;
        setScrollPosition({x, y});
    } else {
        setScrollPosition(scrollPosition());
    }
    m_canvas->requestPaint();
}

void CodeView::layout()
{
    const double scale = window() && window()->scale() > 0 ? window()->scale() : 1.0;
    const ui::Theme& theme = ui::Theme::current();
    if (scale != m_lastScale || theme.darkMode != m_lastDarkMode || theme.fontFamily != m_lastFontFamily) {
        m_lastScale = scale;
        m_lastDarkMode = theme.darkMode;
        m_lastFontFamily = theme.fontFamily;
        invalidateLayouts();
        updateMetrics();
    }
    ScrollView::layout();
}

bool CodeView::scroll(const ui::ScrollEvent& event)
{
    if (!(event.modifiers & ui::ControlModifier)) {
        if (m_animation && m_animation->isRunning()) {
            m_animation->stop();
            setZoom(m_animationTo);
        }
        m_anchored = false;
        return ScrollView::scroll(event);
    }
    if (event.value120Y != 0)
        zoomBy(std::pow(1.25, -event.value120Y / 120.0), m_pointer, true);
    else if (event.deltaY != 0)
        zoomBy(std::pow(1.006, -event.deltaY), m_pointer, false);
    return true;
}

bool CodeView::gesture(const ui::GestureEvent& event)
{
    if (event.type == ui::GestureEvent::Type::PinchBegin) {
        m_pinchScale = 1.0;
        return true;
    }
    if (event.type == ui::GestureEvent::Type::PinchUpdate) {
        const double delta = event.scale / m_pinchScale;
        m_pinchScale = event.scale;
        zoomTo(m_zoom * delta, m_pointer, false);
        return true;
    }
    return event.type == ui::GestureEvent::Type::PinchEnd;
}

void CodeView::hoverMove(const ui::PointerEvent& event)
{
    m_pointer = event.position;
}

CodeView::Position CodeView::positionAt(ui::PointF contentPos)
{
    if (m_doc.lines.empty())
        return {};
    const int line = std::clamp(int(std::floor((contentPos.y - m_topInset - kCodePadding) / m_lineHeight)),
                                0, lineCount() - 1);
    ui::TextLayout* layout = layoutForLine(line);
    const double relX = contentPos.x - (gutterWidth() + kCodePadding);
    const size_t col = layout && layout->lineCount() > 0 ? layout->xToCursor(0, relX) : 0;
    return {line, std::min(col, m_doc.lines[size_t(line)].text.size())};
}

void CodeView::setSelection(Position anchor, Position focus)
{
    if (anchor == m_anchor && focus == m_focus)
        return;
    m_anchor = anchor;
    m_focus = focus;
    m_canvas->requestPaint();
    if (onSelectionChanged)
        onSelectionChanged();
}

void CodeView::selectAll()
{
    if (m_doc.lines.empty())
        return;
    const int last = lineCount() - 1;
    setSelection({0, 0}, {last, m_doc.lines[size_t(last)].text.size()});
}

void CodeView::clearSelection()
{
    setSelection({}, {});
}

std::string CodeView::selectedText() const
{
    if (!hasSelection() || m_doc.lines.empty())
        return {};
    const Position start = std::min(m_anchor, m_focus);
    const Position end = std::max(m_anchor, m_focus);
    if (start.line == end.line) {
        const std::string& line = m_doc.lines[size_t(start.line)].text;
        const size_t s = std::min(start.column, line.size());
        const size_t e = std::min(end.column, line.size());
        return line.substr(s, e - s);
    }
    std::string out = m_doc.lines[size_t(start.line)].text.substr(
            std::min(start.column, m_doc.lines[size_t(start.line)].text.size()));
    for (int l = start.line + 1; l < end.line; ++l) {
        out.push_back('\n');
        out += m_doc.lines[size_t(l)].text;
    }
    out.push_back('\n');
    const std::string& lastLine = m_doc.lines[size_t(end.line)].text;
    out += lastLine.substr(0, std::min(end.column, lastLine.size()));
    return out;
}

void CodeView::copy()
{
    const std::string text = hasSelection() ? selectedText() : fullText();
    if (!text.empty())
        ui::Clipboard::setText(text);
}

void CodeView::setSearch(const std::string& query)
{
    m_query = query;
    m_matches.clear();
    m_currentMatch = -1;
    if (!query.empty()) {
        const std::string needle = toLowerAscii(query);
        for (int line = 0; line < lineCount(); ++line) {
            const std::string hay = toLowerAscii(m_doc.lines[size_t(line)].text);
            size_t pos = 0;
            while ((pos = hay.find(needle, pos)) != std::string::npos) {
                m_matches.push_back({line, pos, needle.size()});
                pos += needle.size();
            }
        }
        if (!m_matches.empty()) {
            const int topLine = std::max(0, int((scrollPosition().y - m_topInset) / m_lineHeight));
            m_currentMatch = 0;
            for (size_t i = 0; i < m_matches.size(); ++i) {
                if (m_matches[i].line >= topLine) {
                    m_currentMatch = int(i);
                    break;
                }
            }
            scrollToMatch();
        }
    }
    m_canvas->requestPaint();
    if (onSearchChanged)
        onSearchChanged();
}

void CodeView::findNext(bool backwards)
{
    if (m_matches.empty())
        return;
    const int n = int(m_matches.size());
    if (m_currentMatch < 0)
        m_currentMatch = 0;
    else
        m_currentMatch = (m_currentMatch + (backwards ? -1 : 1) + n) % n;
    scrollToMatch();
    m_canvas->requestPaint();
    if (onSearchChanged)
        onSearchChanged();
}

void CodeView::scrollToMatch()
{
    if (m_currentMatch < 0 || m_currentMatch >= int(m_matches.size()))
        return;
    const Match& m = m_matches[size_t(m_currentMatch)];
    const double y = m_topInset + kCodePadding + m.line * m_lineHeight;
    ui::TextLayout* layout = layoutForLine(m.line);
    const double x0 = gutterWidth() + kCodePadding + (layout ? layout->cursorToX(0, m.start) : 0);
    const double x1 = gutterWidth() + kCodePadding + (layout ? layout->cursorToX(0, m.start + m.length) : 40);
    const ui::PointF pan = scrollPosition();
    const ui::SizeF vp = geometry().size();
    double targetX = pan.x;
    double targetY = pan.y;
    if (y < pan.y + m_topInset + 24 || y + m_lineHeight > pan.y + vp.height - 24)
        targetY = std::max(0.0, y - m_topInset - (vp.height - m_topInset) * 0.4);
    if (x0 < pan.x + gutterWidth() + 8 || x1 > pan.x + vp.width - 16)
        targetX = std::max(0.0, x0 - gutterWidth() - 40);
    setScrollPosition({targetX, targetY});
}
