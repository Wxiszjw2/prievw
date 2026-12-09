// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#include "docconverter.h"

#include "base/paths.h"
#include "base/strings.h"
#include "ui/image.h"

#include <cairo/cairo-ft.h>
#include <cairo/cairo-pdf.h>
#include <cairo/cairo.h>
#include <fontconfig/fontconfig.h>
#include <libxml/parser.h>
#include <libxml/tree.h>
#include <zip.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <mutex>
#include <optional>
#include <poll.h>
#include <signal.h>
#include <sstream>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#include <vector>

namespace fs = std::filesystem;
using cutefish::ui::Color;

namespace {

static constexpr int kConverterVersion = 2;

std::string lowerExt(const std::string& path)
{
    std::string ext = fs::path(path).extension().string();
    for (char& c : ext)
        c = char(std::tolower(static_cast<unsigned char>(c)));
    return ext;
}

std::string toLower(std::string s)
{
    for (char& c : s)
        c = char(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

std::string trim(std::string_view s)
{
    size_t a = 0;
    while (a < s.size() && std::isspace(static_cast<unsigned char>(s[a])))
        ++a;
    size_t b = s.size();
    while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1])))
        --b;
    return std::string(s.substr(a, b - a));
}

void appendUtf8(std::string& out, uint32_t cp)
{
    if (cp == 0 || cp > 0x10FFFF)
        return;
    if (cp < 0x80) {
        out.push_back(char(cp));
    } else if (cp < 0x800) {
        out.push_back(char(0xC0 | (cp >> 6)));
        out.push_back(char(0x80 | (cp & 0x3F)));
    } else if (cp < 0x10000) {
        out.push_back(char(0xE0 | (cp >> 12)));
        out.push_back(char(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back(char(0x80 | (cp & 0x3F)));
    } else {
        out.push_back(char(0xF0 | (cp >> 18)));
        out.push_back(char(0x80 | ((cp >> 12) & 0x3F)));
        out.push_back(char(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back(char(0x80 | (cp & 0x3F)));
    }
}

std::string utf16LeToUtf8(const uint8_t* data, size_t byteLen)
{
    std::string out;
    out.reserve(byteLen / 2);
    for (size_t i = 0; i + 1 < byteLen; i += 2) {
        uint16_t u = uint16_t(data[i]) | (uint16_t(data[i + 1]) << 8);
        if (u == '\r') {
            out.push_back('\n');
            continue;
        }
        if (u == 0x07) {
            out.push_back('\t');
            continue;
        }
        if (u >= 0xD800 && u <= 0xDBFF && i + 3 < byteLen) {
            uint16_t u2 = uint16_t(data[i + 2]) | (uint16_t(data[i + 3]) << 8);
            if (u2 >= 0xDC00 && u2 <= 0xDFFF) {
                uint32_t cp = 0x10000u + ((uint32_t(u - 0xD800) << 10) | uint32_t(u2 - 0xDC00));
                appendUtf8(out, cp);
                i += 2;
                continue;
            }
        }
        if (u >= 0x20 || u == '\n' || u == '\t')
            appendUtf8(out, u);
    }
    return out;
}

std::string cp1252ToUtf8(const uint8_t* data, size_t len)
{
    static constexpr uint16_t kCp1252[32] = {
        0x20AC, 0x0081, 0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021,
        0x02C6, 0x2030, 0x0160, 0x2039, 0x0152, 0x008D, 0x017D, 0x008F,
        0x0090, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014,
        0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0x009D, 0x017E, 0x0178,
    };
    std::string out;
    out.reserve(len);
    for (size_t i = 0; i < len; ++i) {
        uint8_t b = data[i];
        if (b == '\r') {
            out.push_back('\n');
        } else if (b == 0x07) {
            out.push_back('\t');
        } else if (b < 0x80) {
            if (b >= 0x20 || b == '\n' || b == '\t')
                out.push_back(char(b));
        } else if (b < 0xA0) {
            appendUtf8(out, kCp1252[b - 0x80]);
        } else {
            appendUtf8(out, b);
        }
    }
    return out;
}

std::optional<Color> parseHexColor(const std::string& hex)
{
    std::string s = hex;
    if (!s.empty() && s[0] == '#')
        s.erase(0, 1);
    if (s.size() != 6)
        return std::nullopt;
    for (char c : s) {
        if (!std::isxdigit(static_cast<unsigned char>(c)))
            return std::nullopt;
    }
    uint32_t v = uint32_t(std::strtoul(s.c_str(), nullptr, 16));
    return Color::rgb(v);
}

// --- Cairo PDF Painter with Fontconfig-matched system fonts ---

std::mutex& fontconfigMutex()
{
    static std::mutex m;
    return m;
}

cairo_font_face_t* matchFontFace(const char* family, bool bold, bool italic)
{
    std::lock_guard<std::mutex> lock(fontconfigMutex());
    FcInit();
    FcPattern* pat = FcPatternCreate();
    FcPatternAddString(pat, FC_FAMILY, reinterpret_cast<const FcChar8*>(family));
    FcPatternAddInteger(pat, FC_WEIGHT, bold ? FC_WEIGHT_BOLD : FC_WEIGHT_REGULAR);
    FcPatternAddInteger(pat, FC_SLANT, italic ? FC_SLANT_ITALIC : FC_SLANT_ROMAN);
    FcConfigSubstitute(nullptr, pat, FcMatchPattern);
    FcDefaultSubstitute(pat);
    FcResult res = FcResultMatch;
    FcPattern* match = FcFontMatch(nullptr, pat, &res);
    FcPatternDestroy(pat);
    if (!match)
        return nullptr;
    cairo_font_face_t* face = cairo_ft_font_face_create_for_pattern(match);
    FcPatternDestroy(match);
    return face;
}

struct StyledRun
{
    std::string text;
    double sizePt = 11.0;
    bool bold = false;
    bool italic = false;
    bool mono = false;
    Color color = Color::rgb(0x1E222A);
};

enum class HAlign {
    Left,
    Center,
    Right,
};

class PdfCanvas
{
public:
    explicit PdfCanvas(const std::string& outputPath, double initialW = 595.0, double initialH = 842.0)
        : m_pageW(initialW)
        , m_pageH(initialH)
    {
        m_surface = cairo_pdf_surface_create(outputPath.c_str(), initialW, initialH);
        if (cairo_surface_status(m_surface) == CAIRO_STATUS_SUCCESS) {
            m_cr = cairo_create(m_surface);
        }
        m_regular = matchFontFace("sans-serif", false, false);
        m_bold = matchFontFace("sans-serif", true, false);
        m_italic = matchFontFace("sans-serif", false, true);
        m_boldItalic = matchFontFace("sans-serif", true, true);
        m_mono = matchFontFace("monospace", false, false);
    }

    ~PdfCanvas()
    {
        if (m_cr)
            cairo_destroy(m_cr);
        if (m_surface)
            cairo_surface_destroy(m_surface);
        for (cairo_font_face_t* f : {m_regular, m_bold, m_italic, m_boldItalic, m_mono}) {
            if (f)
                cairo_font_face_destroy(f);
        }
    }

    bool ok() const { return m_surface && m_cr && cairo_surface_status(m_surface) == CAIRO_STATUS_SUCCESS; }

    void startPage(double w, double h)
    {
        if (m_hasPage)
            cairo_show_page(m_cr);
        if (w != m_pageW || h != m_pageH) {
            m_pageW = w;
            m_pageH = h;
            cairo_pdf_surface_set_size(m_surface, w, h);
        }
        m_hasPage = true;
    }

    void finish()
    {
        if (m_hasPage && m_cr) {
            cairo_show_page(m_cr);
            m_hasPage = false;
        }
        if (m_surface)
            cairo_surface_finish(m_surface);
    }

    double pageW() const { return m_pageW; }
    double pageH() const { return m_pageH; }

    void setFont(double sizePt, bool bold, bool italic, bool mono = false)
    {
        cairo_font_face_t* face = mono ? m_mono
                : (bold && italic)     ? m_boldItalic
                : bold                 ? m_bold
                : italic               ? m_italic
                                       : m_regular;
        if (face)
            cairo_set_font_face(m_cr, face);
        else
            cairo_select_font_face(m_cr, mono ? "monospace" : "sans-serif",
                                   italic ? CAIRO_FONT_SLANT_ITALIC : CAIRO_FONT_SLANT_NORMAL,
                                   bold ? CAIRO_FONT_WEIGHT_BOLD : CAIRO_FONT_WEIGHT_NORMAL);
        cairo_set_font_size(m_cr, std::max(4.0, sizePt));
    }

    double textWidth(const std::string& text, double sizePt, bool bold, bool italic, bool mono = false)
    {
        if (text.empty())
            return 0;
        setFont(sizePt, bold, italic, mono);
        cairo_text_extents_t ext {};
        cairo_text_extents(m_cr, text.c_str(), &ext);
        return ext.x_advance;
    }

    void fillRect(double x, double y, double w, double h, Color color, double radius = 0)
    {
        if (w <= 0 || h <= 0 || color.a == 0)
            return;
        cairo_set_source_rgba(m_cr, color.r / 255.0, color.g / 255.0, color.b / 255.0, color.a / 255.0);
        roundedPath(x, y, w, h, radius);
        cairo_fill(m_cr);
    }

    void strokeRect(double x, double y, double w, double h, Color color, double lineW = 0.75, double radius = 0)
    {
        if (w <= 0 || h <= 0 || color.a == 0 || lineW <= 0)
            return;
        cairo_set_source_rgba(m_cr, color.r / 255.0, color.g / 255.0, color.b / 255.0, color.a / 255.0);
        cairo_set_line_width(m_cr, lineW);
        roundedPath(x, y, w, h, radius);
        cairo_stroke(m_cr);
    }

    void drawLine(double x1, double y1, double x2, double y2, Color color, double width = 0.75)
    {
        cairo_set_source_rgba(m_cr, color.r / 255.0, color.g / 255.0, color.b / 255.0, color.a / 255.0);
        cairo_set_line_width(m_cr, width);
        cairo_move_to(m_cr, x1, y1);
        cairo_line_to(m_cr, x2, y2);
        cairo_stroke(m_cr);
    }

    void drawText(double x, double baselineY, const std::string& text, double sizePt, Color color,
                  bool bold = false, bool italic = false, bool mono = false)
    {
        if (text.empty())
            return;
        setFont(sizePt, bold, italic, mono);
        cairo_set_source_rgba(m_cr, color.r / 255.0, color.g / 255.0, color.b / 255.0, color.a / 255.0);
        cairo_move_to(m_cr, x, baselineY);
        cairo_show_text(m_cr, text.c_str());
    }

    bool drawImageBytes(const std::string& bytes, double x, double y, double maxW, double maxH,
                        bool stretchExact = false, double* drawnH = nullptr)
    {
        if (bytes.empty() || maxW <= 0 || maxH <= 0)
            return false;
        static std::atomic<uint64_t> seq {0};
        const fs::path tmp = fs::temp_directory_path()
                / ("preview-img-" + std::to_string(getpid()) + "-" + std::to_string(++seq) + ".img");
        {
            std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
            out.write(bytes.data(), std::streamsize(bytes.size()));
        }
        cutefish::ui::Image img = cutefish::ui::Image::fromFile(tmp.string());
        std::error_code ec;
        fs::remove(tmp, ec);
        if (img.isNull())
            return false;

        const int w = img.width();
        const int h = img.height();
        std::vector<uint32_t> premul(size_t(w) * size_t(h));
        const uint32_t* src = img.bits();
        for (size_t i = 0; i < premul.size(); ++i) {
            const uint32_t argb = src[i];
            const uint32_t a = (argb >> 24) & 0xFF;
            if (a == 255) {
                premul[i] = argb;
            } else if (a == 0) {
                premul[i] = 0;
            } else {
                const uint32_t r = (((argb >> 16) & 0xFF) * a + 127) / 255;
                const uint32_t g = (((argb >> 8) & 0xFF) * a + 127) / 255;
                const uint32_t b = ((argb & 0xFF) * a + 127) / 255;
                premul[i] = (a << 24) | (r << 16) | (g << 8) | b;
            }
        }
        cairo_surface_t* imgSurf = cairo_image_surface_create_for_data(
                reinterpret_cast<unsigned char*>(premul.data()), CAIRO_FORMAT_ARGB32, w, h, w * 4);
        if (cairo_surface_status(imgSurf) != CAIRO_STATUS_SUCCESS) {
            cairo_surface_destroy(imgSurf);
            return false;
        }
        double targetW = maxW;
        double targetH = maxH;
        if (!stretchExact) {
            const double scale = std::min(maxW / double(w), maxH / double(h));
            targetW = w * scale;
            targetH = h * scale;
        }
        cairo_save(m_cr);
        cairo_translate(m_cr, x, y);
        cairo_scale(m_cr, targetW / double(w), targetH / double(h));
        cairo_set_source_surface(m_cr, imgSurf, 0, 0);
        cairo_pattern_set_filter(cairo_get_source(m_cr), CAIRO_FILTER_BILINEAR);
        cairo_paint(m_cr);
        cairo_restore(m_cr);
        cairo_surface_destroy(imgSurf);
        if (drawnH)
            *drawnH = targetH;
        return true;
    }

    struct WrappedLine
    {
        std::vector<StyledRun> runs;
        double width = 0;
        double maxFont = 11.0;
    };

    std::vector<WrappedLine> wrapRuns(const std::vector<StyledRun>& runs, double maxWidth)
    {
        std::vector<WrappedLine> lines;
        WrappedLine current;
        double curW = 0;

        auto pushLine = [&] {
            lines.push_back(std::move(current));
            current = WrappedLine {};
            curW = 0;
        };

        auto appendWord = [&](const StyledRun& token) {
            const double tw = textWidth(token.text, token.sizePt, token.bold, token.italic, token.mono);
            const bool isSpace = token.text == " ";
            if (!current.runs.empty() && !isSpace && curW + tw > maxWidth)
                pushLine();
            if (current.runs.empty() && isSpace)
                return;
            if (tw > maxWidth && !isSpace) {
                // Break overly long token by UTF-8 characters.
                std::string chunk;
                size_t i = 0;
                while (i < token.text.size()) {
                    size_t next = i + 1;
                    while (next < token.text.size() && (static_cast<unsigned char>(token.text[next]) & 0xC0) == 0x80)
                        ++next;
                    std::string candidate = chunk + token.text.substr(i, next - i);
                    double cw = textWidth(candidate, token.sizePt, token.bold, token.italic, token.mono);
                    if (!chunk.empty() && curW + cw > maxWidth) {
                        StyledRun part = token;
                        part.text = chunk;
                        const double pw = textWidth(part.text, part.sizePt, part.bold, part.italic, part.mono);
                        current.runs.push_back(std::move(part));
                        current.width = curW + pw;
                        current.maxFont = std::max(current.maxFont, token.sizePt);
                        pushLine();
                        chunk = token.text.substr(i, next - i);
                    } else {
                        chunk = std::move(candidate);
                    }
                    i = next;
                }
                if (!chunk.empty()) {
                    StyledRun part = token;
                    part.text = chunk;
                    const double pw = textWidth(part.text, part.sizePt, part.bold, part.italic, part.mono);
                    current.runs.push_back(std::move(part));
                    curW += pw;
                    current.width = curW;
                    current.maxFont = std::max(current.maxFont, token.sizePt);
                }
                return;
            }
            if (!current.runs.empty() && current.runs.back().sizePt == token.sizePt
                && current.runs.back().bold == token.bold && current.runs.back().italic == token.italic
                && current.runs.back().mono == token.mono && current.runs.back().color == token.color) {
                current.runs.back().text += token.text;
            } else {
                current.runs.push_back(token);
            }
            curW += tw;
            current.width = curW;
            current.maxFont = std::max(current.maxFont, token.sizePt);
        };

        for (const StyledRun& run : runs) {
            size_t pos = 0;
            while (pos < run.text.size()) {
                if (run.text[pos] == '\n') {
                    pushLine();
                    ++pos;
                    continue;
                }
                if (run.text[pos] == ' ' || run.text[pos] == '\t') {
                    StyledRun space = run;
                    space.text = run.text[pos] == '\t' ? "    " : " ";
                    appendWord(space);
                    ++pos;
                    continue;
                }
                size_t end = pos;
                while (end < run.text.size() && run.text[end] != ' ' && run.text[end] != '\t'
                       && run.text[end] != '\n')
                    ++end;
                StyledRun word = run;
                word.text = run.text.substr(pos, end - pos);
                appendWord(word);
                pos = end;
            }
        }
        if (!current.runs.empty() || lines.empty())
            lines.push_back(std::move(current));
        return lines;
    }

    void drawWrappedLine(const WrappedLine& line, double boxX, double boxW, double baselineY, HAlign align)
    {
        double x = boxX;
        if (align == HAlign::Center)
            x = boxX + std::max(0.0, (boxW - line.width) * 0.5);
        else if (align == HAlign::Right)
            x = boxX + std::max(0.0, boxW - line.width);
        for (const StyledRun& run : line.runs) {
            drawText(x, baselineY, run.text, run.sizePt, run.color, run.bold, run.italic, run.mono);
            x += textWidth(run.text, run.sizePt, run.bold, run.italic, run.mono);
        }
    }

private:
    void roundedPath(double x, double y, double w, double h, double radius)
    {
        if (radius <= 0.1) {
            cairo_rectangle(m_cr, x, y, w, h);
            return;
        }
        double r = std::min({radius, w * 0.5, h * 0.5});
        constexpr double kDeg = 3.14159265358979323846 / 180.0;
        cairo_new_sub_path(m_cr);
        cairo_arc(m_cr, x + w - r, y + r, r, -90 * kDeg, 0);
        cairo_arc(m_cr, x + w - r, y + h - r, r, 0, 90 * kDeg);
        cairo_arc(m_cr, x + r, y + h - r, r, 90 * kDeg, 180 * kDeg);
        cairo_arc(m_cr, x + r, y + r, r, 180 * kDeg, 270 * kDeg);
        cairo_close_path(m_cr);
    }

    cairo_surface_t* m_surface = nullptr;
    cairo_t* m_cr = nullptr;
    cairo_font_face_t* m_regular = nullptr;
    cairo_font_face_t* m_bold = nullptr;
    cairo_font_face_t* m_italic = nullptr;
    cairo_font_face_t* m_boldItalic = nullptr;
    cairo_font_face_t* m_mono = nullptr;
    double m_pageW = 595.0;
    double m_pageH = 842.0;
    bool m_hasPage = false;
};

// --- ZIP & XML Helpers ---

class ZipArchive
{
public:
    explicit ZipArchive(const std::string& path)
    {
        int err = 0;
        m_zip = zip_open(path.c_str(), ZIP_RDONLY, &err);
    }

    ~ZipArchive()
    {
        if (m_zip)
            zip_close(m_zip);
    }

    ZipArchive(const ZipArchive&) = delete;
    ZipArchive& operator=(const ZipArchive&) = delete;

    bool isOpen() const { return m_zip != nullptr; }

    std::optional<std::string> readEntry(const std::string& name) const
    {
        if (!m_zip)
            return std::nullopt;
        struct zip_stat st;
        zip_stat_init(&st);
        if (zip_stat(m_zip, name.c_str(), 0, &st) != 0)
            return std::nullopt;
        if (st.size > 64u * 1024u * 1024u)
            return std::nullopt;
        zip_file_t* f = zip_fopen(m_zip, name.c_str(), 0);
        if (!f)
            return std::nullopt;
        std::string data(size_t(st.size), '\0');
        size_t total = 0;
        while (total < data.size()) {
            zip_int64_t n = zip_fread(f, data.data() + total, data.size() - total);
            if (n <= 0)
                break;
            total += size_t(n);
        }
        zip_fclose(f);
        data.resize(total);
        return data;
    }

    std::vector<std::string> listEntries() const
    {
        std::vector<std::string> out;
        if (!m_zip)
            return out;
        const zip_int64_t count = zip_get_num_entries(m_zip, 0);
        for (zip_int64_t i = 0; i < count; ++i) {
            if (const char* name = zip_get_name(m_zip, zip_uint64_t(i), 0))
                out.emplace_back(name);
        }
        return out;
    }

private:
    zip_t* m_zip = nullptr;
};

struct XmlDocGuard
{
    xmlDocPtr doc = nullptr;
    explicit XmlDocGuard(const std::string& xml)
    {
        if (!xml.empty()) {
            doc = xmlReadMemory(xml.data(), int(xml.size()), "doc.xml", nullptr,
                                XML_PARSE_NONET | XML_PARSE_NOERROR | XML_PARSE_NOWARNING);
        }
    }
    ~XmlDocGuard()
    {
        if (doc)
            xmlFreeDoc(doc);
    }
    XmlDocGuard(const XmlDocGuard&) = delete;
    XmlDocGuard& operator=(const XmlDocGuard&) = delete;
    xmlNodePtr root() const { return doc ? xmlDocGetRootElement(doc) : nullptr; }
};

bool nodeNamed(const xmlNode* node, const char* localName)
{
    return node && node->type == XML_ELEMENT_NODE && node->name
            && std::strcmp(reinterpret_cast<const char*>(node->name), localName) == 0;
}

std::string attrVal(const xmlNode* node, const char* localName)
{
    if (!node)
        return {};
    for (xmlAttrPtr a = node->properties; a; a = a->next) {
        if (a->name && std::strcmp(reinterpret_cast<const char*>(a->name), localName) == 0) {
            xmlChar* v = xmlNodeListGetString(node->doc, a->children, 1);
            std::string out = v ? reinterpret_cast<const char*>(v) : "";
            if (v)
                xmlFree(v);
            return out;
        }
    }
    return {};
}

std::string nodeText(const xmlNode* node)
{
    if (!node)
        return {};
    xmlChar* txt = xmlNodeGetContent(const_cast<xmlNode*>(node));
    std::string out = txt ? reinterpret_cast<const char*>(txt) : "";
    if (txt)
        xmlFree(txt);
    return out;
}

std::string normalizeZipPath(const std::string& baseDir, const std::string& target)
{
    if (target.empty())
        return {};
    if (target[0] == '/')
        return target.substr(1);
    fs::path p = fs::path(baseDir) / target;
    return p.lexically_normal().generic_string();
}

std::map<std::string, std::string> readRels(const ZipArchive& zip, const std::string& relsPath)
{
    std::map<std::string, std::string> rels;
    const auto xml = zip.readEntry(relsPath);
    if (!xml)
        return rels;
    XmlDocGuard doc(*xml);
    xmlNodePtr root = doc.root();
    if (!root)
        return rels;
    for (xmlNodePtr n = root->children; n; n = n->next) {
        if (nodeNamed(n, "Relationship")) {
            std::string id = attrVal(n, "Id");
            std::string target = attrVal(n, "Target");
            if (!id.empty() && !target.empty())
                rels[id] = target;
        }
    }
    return rels;
}

// --- Flowed Document Layout (for DOCX / ODT / RTF / DOC / HTML) ---

struct DocBlock
{
    enum Kind {
        Paragraph,
        Table,
        Image,
        PageBreak,
    };
    Kind kind = Paragraph;
    std::vector<StyledRun> runs;
    HAlign align = HAlign::Left;
    double spaceBefore = 0;
    double spaceAfter = 6;
    double leftIndent = 0;
    bool isBullet = false;
    bool shadedHeader = false;
    std::vector<std::vector<std::vector<StyledRun>>> rows; // Table rows -> cells -> runs
    std::string imageBytes;
};

bool renderBlocksToPdf(const std::vector<DocBlock>& blocks, const std::string& outputPdf)
{
    constexpr double kPageW = 595.0;
    constexpr double kPageH = 842.0;
    constexpr double kMarginX = 48.0;
    constexpr double kMarginTop = 52.0;
    constexpr double kMarginBottom = 52.0;
    constexpr double kContentW = kPageW - 2 * kMarginX;

    PdfCanvas canvas(outputPdf, kPageW, kPageH);
    if (!canvas.ok())
        return false;

    int pageNum = 0;
    double y = kMarginTop;

    auto newPage = [&] {
        canvas.startPage(kPageW, kPageH);
        ++pageNum;
        canvas.fillRect(0, 0, kPageW, kPageH, Color {255, 255, 255, 255});
        y = kMarginTop;
    };

    newPage();

    for (const DocBlock& block : blocks) {
        if (block.kind == DocBlock::PageBreak) {
            newPage();
            continue;
        }
        if (block.kind == DocBlock::Image) {
            const double availH = kPageH - kMarginBottom - y;
            if (availH < 100.0)
                newPage();
            double drawnH = 0;
            if (canvas.drawImageBytes(block.imageBytes, kMarginX, y, kContentW,
                                      std::min(360.0, kPageH - kMarginBottom - y), false, &drawnH)) {
                y += drawnH + 10.0;
            }
            continue;
        }
        if (block.kind == DocBlock::Table) {
            if (block.rows.empty())
                continue;
            size_t maxCols = 1;
            for (const auto& row : block.rows)
                maxCols = std::max(maxCols, row.size());
            const double colW = kContentW / double(maxCols);
            constexpr double kCellPad = 5.0;

            for (size_t r = 0; r < block.rows.size(); ++r) {
                const auto& row = block.rows[r];
                std::vector<std::vector<PdfCanvas::WrappedLine>> wrappedCells(maxCols);
                double rowH = 18.0;
                for (size_t c = 0; c < row.size(); ++c) {
                    wrappedCells[c] = canvas.wrapRuns(row[c], std::max(20.0, colW - 2 * kCellPad));
                    double cellH = kCellPad * 2;
                    for (const auto& wl : wrappedCells[c])
                        cellH += wl.maxFont * 1.35;
                    rowH = std::max(rowH, cellH);
                }
                if (y + rowH > kPageH - kMarginBottom && y > kMarginTop + 10.0)
                    newPage();
                const Color rowBg = (r == 0) ? Color::rgb(0xEEF2F7)
                        : (r % 2 == 1)       ? Color {255, 255, 255, 255}
                                             : Color::rgb(0xFAFBFD);
                for (size_t c = 0; c < maxCols; ++c) {
                    const double cx = kMarginX + double(c) * colW;
                    canvas.fillRect(cx, y, colW, rowH, rowBg);
                    canvas.strokeRect(cx, y, colW, rowH, Color::rgb(0xD0D7DE), 0.6);
                    double cy = y + kCellPad;
                    for (const auto& wl : wrappedCells[c]) {
                        const double lineH = wl.maxFont * 1.35;
                        if (cy + lineH <= kPageH - kMarginBottom + 20.0)
                            canvas.drawWrappedLine(wl, cx + kCellPad, colW - 2 * kCellPad,
                                                   cy + wl.maxFont * 0.95, HAlign::Left);
                        cy += lineH;
                    }
                }
                y += rowH;
            }
            y += 8.0;
            continue;
        }

        // Paragraph
        y += block.spaceBefore;
        const double boxX = kMarginX + block.leftIndent + (block.isBullet ? 14.0 : 0.0);
        const double boxW = std::max(60.0, kPageW - kMarginX - boxX);
        const auto wrapped = canvas.wrapRuns(block.runs, boxW);
        if (wrapped.empty())
            continue;

        bool firstLine = true;
        for (const auto& wl : wrapped) {
            const double lineH = std::max(13.0, wl.maxFont * 1.42);
            if (y + lineH > kPageH - kMarginBottom) {
                newPage();
            }
            if (firstLine && block.isBullet) {
                canvas.drawText(kMarginX + block.leftIndent + 2.0, y + wl.maxFont * 0.95, "•",
                                wl.maxFont, Color::rgb(0x3B82F6), true);
            }
            canvas.drawWrappedLine(wl, boxX, boxW, y + wl.maxFont * 0.95, block.align);
            y += lineH;
            firstLine = false;
        }
        y += block.spaceAfter;
    }

    canvas.finish();
    return canvas.ok();
}

// --- DOCX Converter ---

bool convertDocx(const std::string& path, const std::string& outputPdf)
{
    ZipArchive zip(path);
    if (!zip.isOpen())
        return false;
    const auto docXml = zip.readEntry("word/document.xml");
    if (!docXml)
        return false;
    const auto rels = readRels(zip, "word/_rels/document.xml.rels");

    XmlDocGuard doc(*docXml);
    xmlNodePtr root = doc.root();
    if (!root)
        return false;

    xmlNodePtr body = nullptr;
    for (xmlNodePtr n = root->children; n; n = n->next) {
        if (nodeNamed(n, "body")) {
            body = n;
            break;
        }
    }
    if (!body)
        return false;

    auto extractRuns = [&](xmlNodePtr pNode, double baseSize, bool baseBold, Color baseColor,
                           std::vector<DocBlock>& extraBlocks) {
        std::vector<StyledRun> runs;
        std::function<void(xmlNodePtr, bool, bool, double, Color)> walk;
        walk = [&](xmlNodePtr node, bool curBold, bool curItalic, double curSize, Color curColor) {
            for (xmlNodePtr ch = node->children; ch; ch = ch->next) {
                if (nodeNamed(ch, "r")) {
                    bool rBold = curBold;
                    bool rItalic = curItalic;
                    double rSize = curSize;
                    Color rColor = curColor;
                    for (xmlNodePtr sub = ch->children; sub; sub = sub->next) {
                        if (nodeNamed(sub, "rPr")) {
                            for (xmlNodePtr pr = sub->children; pr; pr = pr->next) {
                                if (nodeNamed(pr, "b")) {
                                    std::string v = attrVal(pr, "val");
                                    rBold = (v != "0" && v != "false");
                                } else if (nodeNamed(pr, "i")) {
                                    std::string v = attrVal(pr, "val");
                                    rItalic = (v != "0" && v != "false");
                                } else if (nodeNamed(pr, "sz")) {
                                    double hp = std::atof(attrVal(pr, "val").c_str());
                                    if (hp > 0)
                                        rSize = std::clamp(hp / 2.0, 7.0, 48.0);
                                } else if (nodeNamed(pr, "color")) {
                                    if (auto c = parseHexColor(attrVal(pr, "val")))
                                        rColor = *c;
                                }
                            }
                        } else if (nodeNamed(sub, "t")) {
                            std::string t = nodeText(sub);
                            if (!t.empty())
                                runs.push_back({std::move(t), rSize, rBold, rItalic, false, rColor});
                        } else if (nodeNamed(sub, "tab")) {
                            runs.push_back({"    ", rSize, rBold, rItalic, false, rColor});
                        } else if (nodeNamed(sub, "br")) {
                            if (attrVal(sub, "type") == "page") {
                                DocBlock br;
                                br.kind = DocBlock::PageBreak;
                                extraBlocks.push_back(std::move(br));
                            } else {
                                runs.push_back({"\n", rSize, rBold, rItalic, false, rColor});
                            }
                        } else if (nodeNamed(sub, "drawing") || nodeNamed(sub, "pict")) {
                            // Find any a:blip r:embed inside drawing.
                            std::function<void(xmlNodePtr)> findBlip = [&](xmlNodePtr d) {
                                for (xmlNodePtr x = d->children; x; x = x->next) {
                                    if (nodeNamed(x, "blip")) {
                                        std::string rId = attrVal(x, "embed");
                                        if (auto it = rels.find(rId); it != rels.end()) {
                                            std::string entry = normalizeZipPath("word", it->second);
                                            if (auto imgBytes = zip.readEntry(entry)) {
                                                DocBlock ib;
                                                ib.kind = DocBlock::Image;
                                                ib.imageBytes = std::move(*imgBytes);
                                                extraBlocks.push_back(std::move(ib));
                                            }
                                        }
                                    } else {
                                        findBlip(x);
                                    }
                                }
                            };
                            findBlip(sub);
                        }
                    }
                } else if (nodeNamed(ch, "hyperlink")) {
                    walk(ch, curBold, curItalic, curSize, Color::rgb(0x1D4ED8));
                }
            }
        };
        walk(pNode, baseBold, false, baseSize, baseColor);
        return runs;
    };

    std::vector<DocBlock> blocks;
    for (xmlNodePtr node = body->children; node; node = node->next) {
        if (nodeNamed(node, "p")) {
            DocBlock block;
            block.kind = DocBlock::Paragraph;
            double baseSize = 11.0;
            bool baseBold = false;
            Color baseColor = Color::rgb(0x1F242D);

            for (xmlNodePtr ch = node->children; ch; ch = ch->next) {
                if (nodeNamed(ch, "pPr")) {
                    for (xmlNodePtr pr = ch->children; pr; pr = pr->next) {
                        if (nodeNamed(pr, "pStyle")) {
                            std::string style = toLower(attrVal(pr, "val"));
                            if (style.find("title") != std::string::npos && style.find("sub") == std::string::npos) {
                                baseSize = 22.0;
                                baseBold = true;
                                block.spaceBefore = 6;
                                block.spaceAfter = 10;
                            } else if (style.find("subtitle") != std::string::npos) {
                                baseSize = 14.0;
                                baseColor = Color::rgb(0x4B5563);
                            } else if (style.find("heading1") != std::string::npos || style == "1") {
                                baseSize = 18.0;
                                baseBold = true;
                                block.spaceBefore = 10;
                                block.spaceAfter = 6;
                            } else if (style.find("heading2") != std::string::npos || style == "2") {
                                baseSize = 15.0;
                                baseBold = true;
                                block.spaceBefore = 8;
                                block.spaceAfter = 5;
                            } else if (style.find("heading") != std::string::npos) {
                                baseSize = 13.0;
                                baseBold = true;
                                block.spaceBefore = 6;
                                block.spaceAfter = 4;
                            }
                        } else if (nodeNamed(pr, "jc")) {
                            std::string jc = attrVal(pr, "val");
                            if (jc == "center")
                                block.align = HAlign::Center;
                            else if (jc == "right")
                                block.align = HAlign::Right;
                        } else if (nodeNamed(pr, "numPr")) {
                            block.isBullet = true;
                            block.leftIndent = 10.0;
                        }
                    }
                }
            }
            std::vector<DocBlock> extra;
            block.runs = extractRuns(node, baseSize, baseBold, baseColor, extra);
            if (!block.runs.empty())
                blocks.push_back(std::move(block));
            else if (extra.empty()) {
                block.runs.push_back({" ", baseSize, false, false, false, baseColor});
                blocks.push_back(std::move(block));
            }
            for (auto& ex : extra)
                blocks.push_back(std::move(ex));
        } else if (nodeNamed(node, "tbl")) {
            DocBlock tbl;
            tbl.kind = DocBlock::Table;
            for (xmlNodePtr tr = node->children; tr; tr = tr->next) {
                if (!nodeNamed(tr, "tr"))
                    continue;
                std::vector<std::vector<StyledRun>> rowCells;
                for (xmlNodePtr tc = tr->children; tc; tc = tc->next) {
                    if (!nodeNamed(tc, "tc"))
                        continue;
                    std::vector<StyledRun> cellRuns;
                    std::vector<DocBlock> dummy;
                    for (xmlNodePtr p = tc->children; p; p = p->next) {
                        if (nodeNamed(p, "p")) {
                            auto pr = extractRuns(p, 9.5, tbl.rows.empty(), Color::rgb(0x1F242D), dummy);
                            if (!cellRuns.empty() && !pr.empty())
                                cellRuns.push_back({"\n", 9.5, false, false, false, Color::rgb(0x1F242D)});
                            cellRuns.insert(cellRuns.end(), pr.begin(), pr.end());
                        }
                    }
                    rowCells.push_back(std::move(cellRuns));
                }
                if (!rowCells.empty())
                    tbl.rows.push_back(std::move(rowCells));
            }
            if (!tbl.rows.empty())
                blocks.push_back(std::move(tbl));
        }
    }

    if (blocks.empty()) {
        DocBlock empty;
        empty.runs.push_back({"(Empty document)", 11.0, false, true, false, Color::rgb(0x6B7280)});
        blocks.push_back(std::move(empty));
    }
    return renderBlocksToPdf(blocks, outputPdf);
}

// --- PPTX Slide Renderer ---

bool convertPptx(const std::string& path, const std::string& outputPdf)
{
    ZipArchive zip(path);
    if (!zip.isOpen())
        return false;
    const auto presXml = zip.readEntry("ppt/presentation.xml");
    if (!presXml)
        return false;

    double slideW = 960.0;
    double slideH = 540.0;
    std::vector<std::string> slidePaths;
    const auto presRels = readRels(zip, "ppt/_rels/presentation.xml.rels");

    {
        XmlDocGuard doc(*presXml);
        xmlNodePtr root = doc.root();
        if (root) {
            for (xmlNodePtr n = root->children; n; n = n->next) {
                if (nodeNamed(n, "sldSz")) {
                    double cx = std::atof(attrVal(n, "cx").c_str());
                    double cy = std::atof(attrVal(n, "cy").c_str());
                    if (cx > 0 && cy > 0) {
                        slideW = cx / 12700.0;
                        slideH = cy / 12700.0;
                    }
                } else if (nodeNamed(n, "sldIdLst")) {
                    for (xmlNodePtr id = n->children; id; id = id->next) {
                        if (nodeNamed(id, "sldId")) {
                            std::string rId = attrVal(id, "id");
                            // In presentation.xml, r:id attribute local name is "id".
                            for (xmlAttrPtr a = id->properties; a; a = a->next) {
                                if (a->ns && a->ns->prefix
                                    && std::strcmp(reinterpret_cast<const char*>(a->ns->prefix), "r") == 0
                                    && a->name && std::strcmp(reinterpret_cast<const char*>(a->name), "id") == 0) {
                                    xmlChar* v = xmlNodeListGetString(id->doc, a->children, 1);
                                    if (v) {
                                        rId = reinterpret_cast<const char*>(v);
                                        xmlFree(v);
                                    }
                                    break;
                                }
                            }
                            if (auto it = presRels.find(rId); it != presRels.end())
                                slidePaths.push_back(normalizeZipPath("ppt", it->second));
                        }
                    }
                }
            }
        }
    }

    if (slidePaths.empty()) {
        for (const std::string& entry : zip.listEntries()) {
            if (entry.starts_with("ppt/slides/slide") && entry.ends_with(".xml"))
                slidePaths.push_back(entry);
        }
        std::sort(slidePaths.begin(), slidePaths.end());
    }
    if (slidePaths.empty())
        return false;

    // Theme colors fallback palette.
    std::map<std::string, Color> scheme {
        {"dk1", Color::rgb(0x111827)},   {"tx1", Color::rgb(0x111827)},
        {"lt1", Color::rgb(0xFFFFFF)},   {"bg1", Color::rgb(0xFFFFFF)},
        {"dk2", Color::rgb(0x1E293B)},   {"tx2", Color::rgb(0x334155)},
        {"lt2", Color::rgb(0xF1F5F9)},   {"bg2", Color::rgb(0xF1F5F9)},
        {"accent1", Color::rgb(0x2563EB)}, {"accent2", Color::rgb(0xEA580C)},
        {"accent3", Color::rgb(0x64748B)}, {"accent4", Color::rgb(0xEAB308)},
        {"accent5", Color::rgb(0x0284C7)}, {"accent6", Color::rgb(0x16A34A)},
    };
    if (auto themeXml = zip.readEntry("ppt/theme/theme1.xml")) {
        XmlDocGuard tdoc(*themeXml);
        std::function<void(xmlNodePtr)> scanScheme = [&](xmlNodePtr node) {
            for (xmlNodePtr n = node ? node->children : nullptr; n; n = n->next) {
                if (nodeNamed(n, "clrScheme")) {
                    for (xmlNodePtr c = n->children; c; c = c->next) {
                        if (c->type != XML_ELEMENT_NODE || !c->name)
                            continue;
                        const std::string key = reinterpret_cast<const char*>(c->name);
                        for (xmlNodePtr v = c->children; v; v = v->next) {
                            if (nodeNamed(v, "srgbClr")) {
                                if (auto parsed = parseHexColor(attrVal(v, "val")))
                                    scheme[key] = *parsed;
                            } else if (nodeNamed(v, "sysClr")) {
                                if (auto parsed = parseHexColor(attrVal(v, "lastClr")))
                                    scheme[key] = *parsed;
                            }
                        }
                    }
                } else {
                    scanScheme(n);
                }
            }
        };
        scanScheme(tdoc.root());
    }

    auto readColor = [&](xmlNodePtr fillNode) -> std::optional<Color> {
        for (xmlNodePtr c = fillNode ? fillNode->children : nullptr; c; c = c->next) {
            if (nodeNamed(c, "srgbClr"))
                return parseHexColor(attrVal(c, "val"));
            if (nodeNamed(c, "schemeClr")) {
                if (auto it = scheme.find(attrVal(c, "val")); it != scheme.end())
                    return it->second;
            }
        }
        return std::nullopt;
    };

    struct Box
    {
        double x = 0, y = 0, w = 0, h = 0;
    };

    auto readXfrm = [](xmlNodePtr node) -> std::optional<Box> {
        for (xmlNodePtr c = node ? node->children : nullptr; c; c = c->next) {
            if (nodeNamed(c, "xfrm")) {
                Box b;
                for (xmlNodePtr sub = c->children; sub; sub = sub->next) {
                    if (nodeNamed(sub, "off")) {
                        b.x = std::atof(attrVal(sub, "x").c_str()) / 12700.0;
                        b.y = std::atof(attrVal(sub, "y").c_str()) / 12700.0;
                    } else if (nodeNamed(sub, "ext")) {
                        b.w = std::atof(attrVal(sub, "cx").c_str()) / 12700.0;
                        b.h = std::atof(attrVal(sub, "cy").c_str()) / 12700.0;
                    }
                }
                if (b.w > 0 && b.h > 0)
                    return b;
            }
        }
        return std::nullopt;
    };

    PdfCanvas canvas(outputPdf, slideW, slideH);
    if (!canvas.ok())
        return false;

    for (size_t sIdx = 0; sIdx < slidePaths.size(); ++sIdx) {
        const std::string& slidePath = slidePaths[sIdx];
        const auto slideXml = zip.readEntry(slidePath);
        if (!slideXml)
            continue;
        const fs::path sp(slidePath);
        const std::string relsPath = (sp.parent_path() / "_rels" / (sp.filename().string() + ".rels")).generic_string();
        const auto slideRels = readRels(zip, relsPath);

        XmlDocGuard doc(*slideXml);
        xmlNodePtr root = doc.root();
        if (!root)
            continue;

        canvas.startPage(slideW, slideH);
        Color bgColor {255, 255, 255, 255};

        xmlNodePtr cSld = nullptr;
        for (xmlNodePtr n = root->children; n; n = n->next) {
            if (nodeNamed(n, "cSld")) {
                cSld = n;
                break;
            }
        }
        if (cSld) {
            for (xmlNodePtr n = cSld->children; n; n = n->next) {
                if (nodeNamed(n, "bg")) {
                    for (xmlNodePtr b = n->children; b; b = b->next) {
                        if (nodeNamed(b, "bgPr")) {
                            for (xmlNodePtr fill = b->children; fill; fill = fill->next) {
                                if (nodeNamed(fill, "solidFill")) {
                                    if (auto c = readColor(fill))
                                        bgColor = *c;
                                }
                            }
                        }
                    }
                }
            }
        }
        canvas.fillRect(0, 0, slideW, slideH, bgColor);

        const bool darkBg = (int(bgColor.r) * 299 + int(bgColor.g) * 587 + int(bgColor.b) * 114) < 128000;
        const Color defaultText = darkBg ? Color {248, 250, 252, 255} : Color::rgb(0x1E293B);

        std::function<void(xmlNodePtr, double, double)> renderTree = [&](xmlNodePtr tree, double ox, double oy) {
            for (xmlNodePtr n = tree ? tree->children : nullptr; n; n = n->next) {
                if (nodeNamed(n, "grpSp")) {
                    renderTree(n, ox, oy);
                    continue;
                }
                if (nodeNamed(n, "pic")) {
                    xmlNodePtr spPr = nullptr;
                    xmlNodePtr blipFill = nullptr;
                    for (xmlNodePtr ch = n->children; ch; ch = ch->next) {
                        if (nodeNamed(ch, "spPr"))
                            spPr = ch;
                        else if (nodeNamed(ch, "blipFill"))
                            blipFill = ch;
                    }
                    auto box = readXfrm(spPr);
                    if (box && blipFill) {
                        for (xmlNodePtr ch = blipFill->children; ch; ch = ch->next) {
                            if (nodeNamed(ch, "blip")) {
                                std::string rId = attrVal(ch, "embed");
                                if (auto it = slideRels.find(rId); it != slideRels.end()) {
                                    std::string entry = normalizeZipPath(sp.parent_path().generic_string(), it->second);
                                    if (auto bytes = zip.readEntry(entry))
                                        canvas.drawImageBytes(*bytes, ox + box->x, oy + box->y, box->w, box->h, true);
                                }
                            }
                        }
                    }
                    continue;
                }
                if (nodeNamed(n, "graphicFrame")) {
                    auto box = readXfrm(n);
                    if (!box)
                        continue;
                    std::function<xmlNodePtr(xmlNodePtr)> findTbl = [&](xmlNodePtr node) -> xmlNodePtr {
                        for (xmlNodePtr c = node->children; c; c = c->next) {
                            if (nodeNamed(c, "tbl"))
                                return c;
                            if (xmlNodePtr f = findTbl(c))
                                return f;
                        }
                        return nullptr;
                    };
                    if (xmlNodePtr tbl = findTbl(n)) {
                        std::vector<std::vector<std::string>> rows;
                        size_t maxCols = 1;
                        for (xmlNodePtr tr = tbl->children; tr; tr = tr->next) {
                            if (!nodeNamed(tr, "tr"))
                                continue;
                            std::vector<std::string> cells;
                            for (xmlNodePtr tc = tr->children; tc; tc = tc->next) {
                                if (nodeNamed(tc, "tc"))
                                    cells.push_back(trim(nodeText(tc)));
                            }
                            maxCols = std::max(maxCols, cells.size());
                            if (!cells.empty())
                                rows.push_back(std::move(cells));
                        }
                        if (!rows.empty()) {
                            const double cw = box->w / double(maxCols);
                            const double rh = box->h / double(rows.size());
                            for (size_t r = 0; r < rows.size(); ++r) {
                                for (size_t c = 0; c < maxCols; ++c) {
                                    const double cx = ox + box->x + double(c) * cw;
                                    const double cy = oy + box->y + double(r) * rh;
                                    canvas.fillRect(cx, cy, cw, rh,
                                                    r == 0 ? Color::rgb(0xE2E8F0) : Color {255, 255, 255, 230});
                                    canvas.strokeRect(cx, cy, cw, rh, Color::rgb(0xCBD5E1), 0.7);
                                    if (c < rows[r].size()) {
                                        auto wl = canvas.wrapRuns({{rows[r][c], 11.0, r == 0, false, false,
                                                                    Color::rgb(0x1E293B)}},
                                                                  std::max(20.0, cw - 8.0));
                                        double ty = cy + 6.0;
                                        for (const auto& l : wl) {
                                            if (ty + 14.0 <= cy + rh)
                                                canvas.drawWrappedLine(l, cx + 4.0, cw - 8.0, ty + 10.0, HAlign::Left);
                                            ty += 14.0;
                                        }
                                    }
                                }
                            }
                        }
                    }
                    continue;
                }
                if (!nodeNamed(n, "sp"))
                    continue;

                bool isTitle = false;
                bool isSubTitle = false;
                xmlNodePtr spPr = nullptr;
                xmlNodePtr txBody = nullptr;
                for (xmlNodePtr ch = n->children; ch; ch = ch->next) {
                    if (nodeNamed(ch, "nvSpPr")) {
                        std::function<void(xmlNodePtr)> scanNv = [&](xmlNodePtr nv) {
                            for (xmlNodePtr x = nv->children; x; x = x->next) {
                                if (nodeNamed(x, "ph")) {
                                    std::string pt = attrVal(x, "type");
                                    if (pt == "title" || pt == "ctrTitle")
                                        isTitle = true;
                                    else if (pt == "subTitle")
                                        isSubTitle = true;
                                } else {
                                    scanNv(x);
                                }
                            }
                        };
                        scanNv(ch);
                    } else if (nodeNamed(ch, "spPr")) {
                        spPr = ch;
                    } else if (nodeNamed(ch, "txBody")) {
                        txBody = ch;
                    }
                }

                auto box = readXfrm(spPr);
                if (!box) {
                    if (isTitle)
                        box = Box {54, 36, slideW - 108, 84};
                    else if (isSubTitle)
                        box = Box {72, 130, slideW - 144, 70};
                    else
                        box = Box {60, 128, slideW - 120, slideH - 180};
                }
                const double sx = ox + box->x;
                const double sy = oy + box->y;
                const double sw = box->w;
                const double sh = box->h;

                if (spPr) {
                    double radius = 0;
                    std::optional<Color> fill;
                    std::optional<Color> stroke;
                    double strokeW = 1.0;
                    for (xmlNodePtr ch = spPr->children; ch; ch = ch->next) {
                        if (nodeNamed(ch, "prstGeom") && attrVal(ch, "prst") == "roundRect")
                            radius = 10.0;
                        else if (nodeNamed(ch, "solidFill"))
                            fill = readColor(ch);
                        else if (nodeNamed(ch, "ln")) {
                            double wEmu = std::atof(attrVal(ch, "w").c_str());
                            if (wEmu > 0)
                                strokeW = std::max(0.5, wEmu / 12700.0);
                            for (xmlNodePtr lc = ch->children; lc; lc = lc->next) {
                                if (nodeNamed(lc, "solidFill"))
                                    stroke = readColor(lc);
                            }
                        }
                    }
                    if (fill)
                        canvas.fillRect(sx, sy, sw, sh, *fill, radius);
                    if (stroke)
                        canvas.strokeRect(sx, sy, sw, sh, *stroke, strokeW, radius);
                }

                if (!txBody)
                    continue;
                const double defaultSize = isTitle ? 30.0 : isSubTitle ? 20.0 : 16.0;
                double curY = sy + 8.0;
                const double padX = 10.0;
                const double availW = std::max(30.0, sw - padX * 2);

                for (xmlNodePtr p = txBody->children; p; p = p->next) {
                    if (!nodeNamed(p, "p"))
                        continue;
                    HAlign align = isTitle && isSubTitle ? HAlign::Center : HAlign::Left;
                    bool bullet = false;
                    for (xmlNodePtr ch = p->children; ch; ch = ch->next) {
                        if (nodeNamed(ch, "pPr")) {
                            std::string algn = attrVal(ch, "algn");
                            if (algn == "ctr")
                                align = HAlign::Center;
                            else if (algn == "r")
                                align = HAlign::Right;
                            for (xmlNodePtr b = ch->children; b; b = b->next) {
                                if (nodeNamed(b, "buChar") || nodeNamed(b, "buAutoNum"))
                                    bullet = true;
                            }
                        }
                    }
                    std::vector<StyledRun> runs;
                    for (xmlNodePtr ch = p->children; ch; ch = ch->next) {
                        if (nodeNamed(ch, "r")) {
                            double sz = defaultSize;
                            bool bold = isTitle;
                            bool italic = false;
                            Color col = defaultText;
                            std::string txt;
                            for (xmlNodePtr rc = ch->children; rc; rc = rc->next) {
                                if (nodeNamed(rc, "rPr")) {
                                    double s = std::atof(attrVal(rc, "sz").c_str());
                                    if (s > 0)
                                        sz = std::clamp(s / 100.0, 8.0, 64.0);
                                    if (!attrVal(rc, "b").empty())
                                        bold = attrVal(rc, "b") == "1";
                                    if (!attrVal(rc, "i").empty())
                                        italic = attrVal(rc, "i") == "1";
                                    for (xmlNodePtr fc = rc->children; fc; fc = fc->next) {
                                        if (nodeNamed(fc, "solidFill")) {
                                            if (auto c = readColor(fc))
                                                col = *c;
                                        }
                                    }
                                } else if (nodeNamed(rc, "t")) {
                                    txt += nodeText(rc);
                                }
                            }
                            if (!txt.empty())
                                runs.push_back({std::move(txt), sz, bold, italic, false, col});
                        } else if (nodeNamed(ch, "br")) {
                            runs.push_back({"\n", defaultSize, false, false, false, defaultText});
                        }
                    }
                    if (runs.empty()) {
                        curY += defaultSize * 0.6;
                        continue;
                    }
                    const double bx = sx + padX + (bullet ? 14.0 : 0.0);
                    const double bw = std::max(20.0, availW - (bullet ? 14.0 : 0.0));
                    const auto wrapped = canvas.wrapRuns(runs, bw);
                    bool firstLine = true;
                    for (const auto& wl : wrapped) {
                        const double lh = wl.maxFont * 1.32;
                        if (curY + lh > sy + sh + 6.0)
                            break;
                        if (firstLine && bullet) {
                            canvas.drawText(sx + padX + 2.0, curY + wl.maxFont * 0.92, "•", wl.maxFont,
                                            scheme["accent1"], true);
                        }
                        canvas.drawWrappedLine(wl, bx, bw, curY + wl.maxFont * 0.92, align);
                        curY += lh;
                        firstLine = false;
                    }
                    curY += 4.0;
                }
            }
        };

        if (cSld) {
            for (xmlNodePtr n = cSld->children; n; n = n->next) {
                if (nodeNamed(n, "spTree"))
                    renderTree(n, 0, 0);
            }
        }

        // Slide number badge in bottom-right corner.
        const std::string badge = std::to_string(sIdx + 1) + " / " + std::to_string(slidePaths.size());
        canvas.drawText(slideW - 60.0, slideH - 14.0, badge, 10.0,
                        darkBg ? Color {200, 210, 225, 180} : Color::rgb(0x64748B));
    }

    canvas.finish();
    return canvas.ok();
}

// --- XLSX / ODS Spreadsheet Renderer ---

bool renderGridToPdf(const std::vector<std::pair<std::string, std::vector<std::vector<std::string>>>>& sheets,
                     const std::string& outputPdf)
{
    constexpr double kPageW = 842.0; // A4 landscape
    constexpr double kPageH = 595.0;
    constexpr double kMargin = 36.0;
    constexpr double kContentW = kPageW - 2 * kMargin;

    PdfCanvas canvas(outputPdf, kPageW, kPageH);
    if (!canvas.ok())
        return false;

    for (const auto& [title, rows] : sheets) {
        canvas.startPage(kPageW, kPageH);
        canvas.fillRect(0, 0, kPageW, kPageH, Color {255, 255, 255, 255});
        double y = kMargin;
        canvas.drawText(kMargin, y + 14.0, title, 14.0, Color::rgb(0x0F172A), true);
        y += 26.0;

        size_t maxCols = 1;
        for (const auto& r : rows)
            maxCols = std::max(maxCols, r.size());
        maxCols = std::min<size_t>(maxCols, 12);
        const double colW = kContentW / double(maxCols);

        for (size_t r = 0; r < rows.size(); ++r) {
            std::vector<std::vector<PdfCanvas::WrappedLine>> wrapped(maxCols);
            double rowH = 18.0;
            for (size_t c = 0; c < maxCols; ++c) {
                std::string cell = c < rows[r].size() ? rows[r][c] : std::string();
                wrapped[c] = canvas.wrapRuns({{cell, 9.0, r == 0, false, false, Color::rgb(0x1E293B)}},
                                             std::max(16.0, colW - 8.0));
                rowH = std::max(rowH, double(wrapped[c].size()) * 12.5 + 6.0);
            }
            if (y + rowH > kPageH - kMargin) {
                canvas.startPage(kPageW, kPageH);
                canvas.fillRect(0, 0, kPageW, kPageH, Color {255, 255, 255, 255});
                y = kMargin;
            }
            const Color bg = r == 0 ? Color::rgb(0xE2E8F0)
                    : (r % 2 == 1)  ? Color {255, 255, 255, 255}
                                    : Color::rgb(0xF8FAFC);
            for (size_t c = 0; c < maxCols; ++c) {
                const double cx = kMargin + double(c) * colW;
                canvas.fillRect(cx, y, colW, rowH, bg);
                canvas.strokeRect(cx, y, colW, rowH, Color::rgb(0xCBD5E1), 0.5);
                double cy = y + 3.0;
                for (const auto& wl : wrapped[c]) {
                    canvas.drawWrappedLine(wl, cx + 4.0, colW - 8.0, cy + 9.0, HAlign::Left);
                    cy += 12.5;
                }
            }
            y += rowH;
        }
    }

    canvas.finish();
    return canvas.ok();
}

bool convertXlsx(const std::string& path, const std::string& outputPdf)
{
    ZipArchive zip(path);
    if (!zip.isOpen())
        return false;

    std::vector<std::string> shared;
    if (auto ssXml = zip.readEntry("xl/sharedStrings.xml")) {
        XmlDocGuard doc(*ssXml);
        if (xmlNodePtr root = doc.root()) {
            for (xmlNodePtr si = root->children; si; si = si->next) {
                if (nodeNamed(si, "si"))
                    shared.push_back(nodeText(si));
            }
        }
    }

    std::vector<std::pair<std::string, std::string>> sheetTargets;
    const auto wbRels = readRels(zip, "xl/_rels/workbook.xml.rels");
    if (auto wbXml = zip.readEntry("xl/workbook.xml")) {
        XmlDocGuard doc(*wbXml);
        if (xmlNodePtr root = doc.root()) {
            for (xmlNodePtr n = root->children; n; n = n->next) {
                if (nodeNamed(n, "sheets")) {
                    for (xmlNodePtr s = n->children; s; s = s->next) {
                        if (!nodeNamed(s, "sheet"))
                            continue;
                        std::string name = attrVal(s, "name");
                        std::string rId;
                        for (xmlAttrPtr a = s->properties; a; a = a->next) {
                            if (a->name && std::strcmp(reinterpret_cast<const char*>(a->name), "id") == 0) {
                                xmlChar* v = xmlNodeListGetString(s->doc, a->children, 1);
                                if (v) {
                                    rId = reinterpret_cast<const char*>(v);
                                    xmlFree(v);
                                }
                            }
                        }
                        if (auto it = wbRels.find(rId); it != wbRels.end())
                            sheetTargets.emplace_back(name, normalizeZipPath("xl", it->second));
                    }
                }
            }
        }
    }
    if (sheetTargets.empty())
        sheetTargets.emplace_back("Sheet1", "xl/worksheets/sheet1.xml");

    std::vector<std::pair<std::string, std::vector<std::vector<std::string>>>> sheets;
    for (const auto& [name, target] : sheetTargets) {
        const auto sXml = zip.readEntry(target);
        if (!sXml)
            continue;
        XmlDocGuard doc(*sXml);
        xmlNodePtr root = doc.root();
        if (!root)
            continue;
        std::vector<std::vector<std::string>> rows;
        for (xmlNodePtr n = root->children; n; n = n->next) {
            if (!nodeNamed(n, "sheetData"))
                continue;
            for (xmlNodePtr row = n->children; row; row = row->next) {
                if (!nodeNamed(row, "row"))
                    continue;
                std::vector<std::string> rowCells;
                for (xmlNodePtr c = row->children; c; c = c->next) {
                    if (!nodeNamed(c, "c"))
                        continue;
                    std::string ref = attrVal(c, "r");
                    size_t colIdx = rowCells.size();
                    if (!ref.empty() && std::isalpha(static_cast<unsigned char>(ref[0]))) {
                        colIdx = 0;
                        for (char ch : ref) {
                            if (!std::isalpha(static_cast<unsigned char>(ch)))
                                break;
                            colIdx = colIdx * 26 + size_t(std::toupper(static_cast<unsigned char>(ch)) - 'A' + 1);
                        }
                        if (colIdx > 0)
                            --colIdx;
                    }
                    colIdx = std::min<size_t>(colIdx, 32);
                    if (colIdx >= rowCells.size())
                        rowCells.resize(colIdx + 1);
                    const std::string t = attrVal(c, "t");
                    std::string val;
                    for (xmlNodePtr sub = c->children; sub; sub = sub->next) {
                        if (nodeNamed(sub, "v"))
                            val = nodeText(sub);
                        else if (nodeNamed(sub, "is"))
                            val = nodeText(sub);
                    }
                    if (t == "s" && !val.empty()) {
                        size_t idx = size_t(std::strtoull(val.c_str(), nullptr, 10));
                        if (idx < shared.size())
                            val = shared[idx];
                    }
                    rowCells[colIdx] = std::move(val);
                }
                if (!rowCells.empty())
                    rows.push_back(std::move(rowCells));
            }
        }
        sheets.emplace_back(name.empty() ? "Sheet" : name, std::move(rows));
    }
    if (sheets.empty())
        return false;
    return renderGridToPdf(sheets, outputPdf);
}

// --- OpenDocument (ODT / ODP / ODS) ---

bool convertOdf(const std::string& path, const std::string& ext, const std::string& outputPdf)
{
    ZipArchive zip(path);
    if (!zip.isOpen())
        return false;
    const auto contentXml = zip.readEntry("content.xml");
    if (!contentXml)
        return false;
    XmlDocGuard doc(*contentXml);
    xmlNodePtr root = doc.root();
    if (!root)
        return false;

    xmlNodePtr body = nullptr;
    for (xmlNodePtr n = root->children; n; n = n->next) {
        if (nodeNamed(n, "body")) {
            body = n;
            break;
        }
    }
    if (!body)
        return false;

    if (ext == ".odp") {
        xmlNodePtr pres = nullptr;
        for (xmlNodePtr n = body->children; n; n = n->next) {
            if (nodeNamed(n, "presentation")) {
                pres = n;
                break;
            }
        }
        if (!pres)
            return false;
        constexpr double kSlideW = 960.0;
        constexpr double kSlideH = 540.0;
        PdfCanvas canvas(outputPdf, kSlideW, kSlideH);
        if (!canvas.ok())
            return false;
        int pageCount = 0;
        for (xmlNodePtr page = pres->children; page; page = page->next) {
            if (!nodeNamed(page, "page"))
                continue;
            canvas.startPage(kSlideW, kSlideH);
            canvas.fillRect(0, 0, kSlideW, kSlideH, Color {255, 255, 255, 255});
            ++pageCount;
            double fallbackY = 48.0;
            for (xmlNodePtr frame = page->children; frame; frame = frame->next) {
                if (!nodeNamed(frame, "frame"))
                    continue;
                auto parseCm = [](const std::string& s) -> double {
                    double v = std::atof(s.c_str());
                    if (s.find("cm") != std::string::npos)
                        return v * 28.3465;
                    if (s.find("mm") != std::string::npos)
                        return v * 2.83465;
                    if (s.find("in") != std::string::npos)
                        return v * 72.0;
                    return v;
                };
                double fx = parseCm(attrVal(frame, "x"));
                double fy = parseCm(attrVal(frame, "y"));
                double fw = parseCm(attrVal(frame, "width"));
                double fh = parseCm(attrVal(frame, "height"));
                if (fw <= 0)
                    fw = kSlideW - 96.0;
                if (fh <= 0)
                    fh = 120.0;
                if (fy <= 0)
                    fy = fallbackY;
                if (fx <= 0)
                    fx = 48.0;
                // Scale standard 28cm x 21cm ODP coordinates smoothly if needed.
                if (fx > kSlideW || fy > kSlideH) {
                    fx *= 0.85;
                    fy *= 0.85;
                    fw *= 0.85;
                    fh *= 0.85;
                }
                for (xmlNodePtr ch = frame->children; ch; ch = ch->next) {
                    if (nodeNamed(ch, "image")) {
                        std::string href = attrVal(ch, "href");
                        if (auto bytes = zip.readEntry(href))
                            canvas.drawImageBytes(*bytes, fx, fy, fw, fh, true);
                    } else if (nodeNamed(ch, "text-box")) {
                        double ty = fy + 4.0;
                        const bool titleBox = attrVal(frame, "class") == "title";
                        for (xmlNodePtr p = ch->children; p; p = p->next) {
                            std::string t = trim(nodeText(p));
                            if (t.empty())
                                continue;
                            double sz = titleBox ? 26.0 : 16.0;
                            auto lines = canvas.wrapRuns({{t, sz, titleBox, false, false, Color::rgb(0x1E293B)}},
                                                         std::max(30.0, fw - 8.0));
                            for (const auto& wl : lines) {
                                canvas.drawWrappedLine(wl, fx + 4.0, fw - 8.0, ty + sz * 0.9, HAlign::Left);
                                ty += sz * 1.35;
                            }
                            ty += 4.0;
                        }
                        fallbackY = std::max(fallbackY, ty + 10.0);
                    }
                }
            }
        }
        if (pageCount == 0)
            return false;
        canvas.finish();
        return canvas.ok();
    }

    if (ext == ".ods") {
        xmlNodePtr ss = nullptr;
        for (xmlNodePtr n = body->children; n; n = n->next) {
            if (nodeNamed(n, "spreadsheet")) {
                ss = n;
                break;
            }
        }
        if (!ss)
            return false;
        std::vector<std::pair<std::string, std::vector<std::vector<std::string>>>> sheets;
        for (xmlNodePtr tbl = ss->children; tbl; tbl = tbl->next) {
            if (!nodeNamed(tbl, "table"))
                continue;
            std::string name = attrVal(tbl, "name");
            std::vector<std::vector<std::string>> rows;
            for (xmlNodePtr tr = tbl->children; tr; tr = tr->next) {
                if (!nodeNamed(tr, "table-row"))
                    continue;
                std::vector<std::string> cells;
                for (xmlNodePtr tc = tr->children; tc; tc = tc->next) {
                    if (nodeNamed(tc, "table-cell"))
                        cells.push_back(trim(nodeText(tc)));
                }
                bool anyNonEmpty = std::any_of(cells.begin(), cells.end(),
                                               [](const std::string& s) { return !s.empty(); });
                if (anyNonEmpty)
                    rows.push_back(std::move(cells));
            }
            if (!rows.empty())
                sheets.emplace_back(name.empty() ? "Sheet" : name, std::move(rows));
        }
        return !sheets.empty() && renderGridToPdf(sheets, outputPdf);
    }

    // ODT
    xmlNodePtr textNode = nullptr;
    for (xmlNodePtr n = body->children; n; n = n->next) {
        if (nodeNamed(n, "text")) {
            textNode = n;
            break;
        }
    }
    if (!textNode)
        return false;
    std::vector<DocBlock> blocks;
    std::function<void(xmlNodePtr, bool)> collectOdt = [&](xmlNodePtr parent, bool inList) {
        for (xmlNodePtr n = parent->children; n; n = n->next) {
            if (nodeNamed(n, "h") || nodeNamed(n, "p")) {
                const bool isH = nodeNamed(n, "h");
                const int level = isH ? std::max(1, std::atoi(attrVal(n, "outline-level").c_str())) : 0;
                const double sz = isH ? std::max(13.0, 21.0 - double(level - 1) * 2.5) : 11.0;
                std::string t = nodeText(n);
                if (!t.empty()) {
                    DocBlock b;
                    b.kind = DocBlock::Paragraph;
                    b.isBullet = inList;
                    b.leftIndent = inList ? 12.0 : 0.0;
                    b.spaceBefore = isH ? 8.0 : 0.0;
                    b.spaceAfter = isH ? 5.0 : 5.0;
                    b.runs.push_back({std::move(t), sz, isH, false, false, Color::rgb(0x1F242D)});
                    blocks.push_back(std::move(b));
                }
                // Check inline frames/images.
                std::function<void(xmlNodePtr)> findImg = [&](xmlNodePtr x) {
                    for (xmlNodePtr c = x->children; c; c = c->next) {
                        if (nodeNamed(c, "image")) {
                            if (auto bytes = zip.readEntry(attrVal(c, "href"))) {
                                DocBlock ib;
                                ib.kind = DocBlock::Image;
                                ib.imageBytes = std::move(*bytes);
                                blocks.push_back(std::move(ib));
                            }
                        } else {
                            findImg(c);
                        }
                    }
                };
                findImg(n);
            } else if (nodeNamed(n, "list")) {
                for (xmlNodePtr li = n->children; li; li = li->next)
                    collectOdt(li, true);
            } else if (nodeNamed(n, "table")) {
                DocBlock tbl;
                tbl.kind = DocBlock::Table;
                for (xmlNodePtr tr = n->children; tr; tr = tr->next) {
                    if (!nodeNamed(tr, "table-row"))
                        continue;
                    std::vector<std::vector<StyledRun>> row;
                    for (xmlNodePtr tc = tr->children; tc; tc = tc->next) {
                        if (nodeNamed(tc, "table-cell"))
                            row.push_back({{trim(nodeText(tc)), 9.5, tbl.rows.empty(), false, false,
                                            Color::rgb(0x1F242D)}});
                    }
                    if (!row.empty())
                        tbl.rows.push_back(std::move(row));
                }
                if (!tbl.rows.empty())
                    blocks.push_back(std::move(tbl));
            }
        }
    };
    collectOdt(textNode, false);
    if (blocks.empty())
        return false;
    return renderBlocksToPdf(blocks, outputPdf);
}

// --- RTF Converter ---

bool convertRtfBytes(const std::string& raw, const std::string& outputPdf)
{
    struct RtfState
    {
        bool bold = false;
        bool italic = false;
        double sizePt = 11.0;
        int uc = 1;
        bool skipGroup = false;
    };
    std::vector<RtfState> stack;
    RtfState cur;
    std::vector<DocBlock> blocks;
    DocBlock para;
    std::string runBuf;

    auto flushRun = [&] {
        if (!runBuf.empty()) {
            para.runs.push_back({std::move(runBuf), cur.sizePt, cur.bold, cur.italic, false, Color::rgb(0x1F242D)});
            runBuf.clear();
        }
    };
    auto flushPara = [&] {
        flushRun();
        if (!para.runs.empty()) {
            blocks.push_back(std::move(para));
            para = DocBlock {};
        } else {
            DocBlock blank;
            blank.runs.push_back({" ", cur.sizePt, false, false, false, Color::rgb(0x1F242D)});
            blocks.push_back(std::move(blank));
        }
    };

    const size_t n = raw.size();
    size_t i = 0;
    int skipChars = 0;

    while (i < n) {
        const char ch = raw[i];
        if (ch == '{') {
            flushRun();
            stack.push_back(cur);
            ++i;
            continue;
        }
        if (ch == '}') {
            flushRun();
            if (!stack.empty()) {
                cur = stack.back();
                stack.pop_back();
            }
            ++i;
            continue;
        }
        if (ch == '\r' || ch == '\n') {
            ++i;
            continue;
        }
        if (ch == '\\') {
            ++i;
            if (i >= n)
                break;
            const char esc = raw[i];
            if (esc == '\\' || esc == '{' || esc == '}') {
                if (!cur.skipGroup) {
                    if (skipChars > 0)
                        --skipChars;
                    else
                        runBuf.push_back(esc);
                }
                ++i;
                continue;
            }
            if (esc == '*') {
                cur.skipGroup = true;
                ++i;
                continue;
            }
            if (esc == '\'' && i + 2 < n && std::isxdigit(static_cast<unsigned char>(raw[i + 1]))
                && std::isxdigit(static_cast<unsigned char>(raw[i + 2]))) {
                uint8_t byte = uint8_t(std::strtoul(raw.substr(i + 1, 2).c_str(), nullptr, 16));
                if (!cur.skipGroup) {
                    if (skipChars > 0)
                        --skipChars;
                    else
                        runBuf += cp1252ToUtf8(&byte, 1);
                }
                i += 3;
                continue;
            }
            if (esc == '~') {
                if (!cur.skipGroup && skipChars == 0)
                    runBuf.push_back(' ');
                ++i;
                continue;
            }
            if (!std::isalpha(static_cast<unsigned char>(esc))) {
                ++i;
                continue;
            }
            size_t cmdStart = i;
            while (i < n && std::isalpha(static_cast<unsigned char>(raw[i])))
                ++i;
            std::string cmd = raw.substr(cmdStart, i - cmdStart);
            bool hasParam = false;
            long param = 0;
            if (i < n && (raw[i] == '-' || std::isdigit(static_cast<unsigned char>(raw[i])))) {
                hasParam = true;
                size_t pStart = i;
                if (raw[i] == '-')
                    ++i;
                while (i < n && std::isdigit(static_cast<unsigned char>(raw[i])))
                    ++i;
                param = std::strtol(raw.substr(pStart, i - pStart).c_str(), nullptr, 10);
            }
            if (i < n && raw[i] == ' ')
                ++i;

            if (cmd == "fonttbl" || cmd == "colortbl" || cmd == "stylesheet" || cmd == "info"
                || cmd == "pict" || cmd == "object" || cmd == "header" || cmd == "footer"
                || cmd == "fldinst" || cmd == "datafield") {
                cur.skipGroup = true;
                continue;
            }
            if (cur.skipGroup)
                continue;

            if (cmd == "par" || cmd == "line") {
                flushPara();
            } else if (cmd == "page") {
                flushPara();
                DocBlock br;
                br.kind = DocBlock::PageBreak;
                blocks.push_back(std::move(br));
            } else if (cmd == "tab") {
                runBuf += "    ";
            } else if (cmd == "b") {
                flushRun();
                cur.bold = !hasParam || param != 0;
            } else if (cmd == "i") {
                flushRun();
                cur.italic = !hasParam || param != 0;
            } else if (cmd == "fs" && hasParam && param > 0) {
                flushRun();
                cur.sizePt = std::clamp(double(param) / 2.0, 7.0, 48.0);
            } else if (cmd == "pard") {
                flushRun();
                cur.bold = false;
                cur.italic = false;
                cur.sizePt = 11.0;
            } else if (cmd == "uc" && hasParam) {
                cur.uc = int(std::max<long>(0, param));
            } else if (cmd == "u" && hasParam) {
                uint32_t cp = param < 0 ? uint32_t(param + 65536) : uint32_t(param);
                appendUtf8(runBuf, cp);
                skipChars = cur.uc;
            } else if (cmd == "emdash") {
                appendUtf8(runBuf, 0x2014);
            } else if (cmd == "endash") {
                appendUtf8(runBuf, 0x2013);
            } else if (cmd == "bullet") {
                appendUtf8(runBuf, 0x2022);
            }
            continue;
        }

        if (!cur.skipGroup) {
            if (skipChars > 0)
                --skipChars;
            else if (static_cast<unsigned char>(ch) >= 0x20)
                runBuf.push_back(ch);
        }
        ++i;
    }
    flushRun();
    if (!para.runs.empty())
        blocks.push_back(std::move(para));
    if (blocks.empty())
        return false;
    return renderBlocksToPdf(blocks, outputPdf);
}

// --- Legacy MS-CFB (OLE2) Reader for .doc and .ppt ---

class Ole2File
{
public:
    explicit Ole2File(const std::string& path)
    {
        std::ifstream in(path, std::ios::binary);
        if (!in)
            return;
        in.seekg(0, std::ios::end);
        const std::streamsize sz = in.tellg();
        if (sz < 512 || sz > 128 * 1024 * 1024)
            return;
        in.seekg(0, std::ios::beg);
        m_data.resize(size_t(sz));
        in.read(reinterpret_cast<char*>(m_data.data()), sz);
        parse();
    }

    bool isValid() const { return m_valid; }

    std::optional<std::vector<uint8_t>> stream(const std::string& wanted) const
    {
        for (const Entry& e : m_entries) {
            if (e.type == 2 && toLower(e.name) == toLower(wanted))
                return readEntry(e);
        }
        return std::nullopt;
    }

private:
    struct Entry
    {
        std::string name;
        uint8_t type = 0;
        uint32_t startSector = 0;
        uint64_t size = 0;
    };

    uint16_t u16(size_t off) const
    {
        return off + 2 <= m_data.size()
                ? uint16_t(m_data[off]) | (uint16_t(m_data[off + 1]) << 8)
                : 0;
    }
    uint32_t u32(size_t off) const
    {
        return off + 4 <= m_data.size()
                ? uint32_t(m_data[off]) | (uint32_t(m_data[off + 1]) << 8)
                        | (uint32_t(m_data[off + 2]) << 16) | (uint32_t(m_data[off + 3]) << 24)
                : 0;
    }

    std::vector<uint8_t> readChain(uint32_t startSec, uint64_t maxBytes) const
    {
        std::vector<uint8_t> out;
        uint32_t sec = startSec;
        size_t guard = 0;
        while (sec < 0xFFFFFFFAu && guard++ < m_fat.size() + 4) {
            const size_t off = 512 + size_t(sec) * m_sectorSize;
            if (off + m_sectorSize > m_data.size())
                break;
            out.insert(out.end(), m_data.begin() + std::ptrdiff_t(off),
                       m_data.begin() + std::ptrdiff_t(off + m_sectorSize));
            if (maxBytes > 0 && out.size() >= maxBytes) {
                out.resize(size_t(maxBytes));
                break;
            }
            if (sec >= m_fat.size())
                break;
            sec = m_fat[sec];
        }
        return out;
    }

    std::vector<uint8_t> readEntry(const Entry& e) const
    {
        if (e.size == 0)
            return {};
        if (e.size < m_miniCutoff && !m_miniStream.empty() && !m_miniFat.empty()) {
            std::vector<uint8_t> out;
            uint32_t sec = e.startSector;
            size_t guard = 0;
            while (sec < 0xFFFFFFFAu && guard++ < m_miniFat.size() + 4) {
                const size_t off = size_t(sec) * m_miniSectorSize;
                if (off + m_miniSectorSize > m_miniStream.size())
                    break;
                out.insert(out.end(), m_miniStream.begin() + std::ptrdiff_t(off),
                           m_miniStream.begin() + std::ptrdiff_t(off + m_miniSectorSize));
                if (out.size() >= e.size) {
                    out.resize(size_t(e.size));
                    break;
                }
                if (sec >= m_miniFat.size())
                    break;
                sec = m_miniFat[sec];
            }
            return out;
        }
        return readChain(e.startSector, e.size);
    }

    void parse()
    {
        static constexpr uint8_t kMagic[8] = {0xD0, 0xCF, 0x11, 0xE0, 0xA1, 0xB1, 0x1A, 0xE1};
        if (m_data.size() < 512 || std::memcmp(m_data.data(), kMagic, 8) != 0)
            return;
        const uint16_t sectorShift = u16(0x1E);
        const uint16_t miniShift = u16(0x20);
        m_sectorSize = 1u << std::clamp<uint16_t>(sectorShift, 9, 12);
        m_miniSectorSize = 1u << std::clamp<uint16_t>(miniShift, 6, 9);
        const uint32_t numFat = u32(0x2C);
        const uint32_t dirStart = u32(0x30);
        m_miniCutoff = u32(0x38);
        const uint32_t miniFatStart = u32(0x3C);
        const uint32_t numMiniFat = u32(0x40);
        const uint32_t difatStart = u32(0x44);

        std::vector<uint32_t> fatSectors;
        for (size_t i = 0; i < 109 && fatSectors.size() < numFat; ++i) {
            uint32_t s = u32(0x4C + i * 4);
            if (s < 0xFFFFFFFAu)
                fatSectors.push_back(s);
        }
        uint32_t difat = difatStart;
        size_t difatGuard = 0;
        while (difat < 0xFFFFFFFAu && fatSectors.size() < numFat && difatGuard++ < 256) {
            const size_t off = 512 + size_t(difat) * m_sectorSize;
            if (off + m_sectorSize > m_data.size())
                break;
            const size_t per = m_sectorSize / 4 - 1;
            for (size_t i = 0; i < per && fatSectors.size() < numFat; ++i) {
                uint32_t s = u32(off + i * 4);
                if (s < 0xFFFFFFFAu)
                    fatSectors.push_back(s);
            }
            difat = u32(off + per * 4);
        }

        for (uint32_t fs : fatSectors) {
            const size_t off = 512 + size_t(fs) * m_sectorSize;
            if (off + m_sectorSize > m_data.size())
                break;
            for (size_t i = 0; i + 4 <= m_sectorSize; i += 4)
                m_fat.push_back(u32(off + i));
        }

        const std::vector<uint8_t> dirBytes = readChain(dirStart, 0);
        for (size_t off = 0; off + 128 <= dirBytes.size(); off += 128) {
            uint16_t nameLen = uint16_t(dirBytes[off + 64]) | (uint16_t(dirBytes[off + 65]) << 8);
            nameLen = std::min<uint16_t>(nameLen, 64);
            Entry e;
            if (nameLen >= 2)
                e.name = utf16LeToUtf8(dirBytes.data() + off, nameLen - 2);
            e.type = dirBytes[off + 66];
            e.startSector = uint32_t(dirBytes[off + 116]) | (uint32_t(dirBytes[off + 117]) << 8)
                    | (uint32_t(dirBytes[off + 118]) << 16) | (uint32_t(dirBytes[off + 119]) << 24);
            e.size = uint64_t(dirBytes[off + 120]) | (uint64_t(dirBytes[off + 121]) << 8)
                    | (uint64_t(dirBytes[off + 122]) << 16) | (uint64_t(dirBytes[off + 123]) << 24);
            m_entries.push_back(std::move(e));
        }
        if (m_entries.empty())
            return;

        if (miniFatStart < 0xFFFFFFFAu && numMiniFat > 0) {
            const std::vector<uint8_t> mf = readChain(miniFatStart, size_t(numMiniFat) * m_sectorSize);
            for (size_t i = 0; i + 4 <= mf.size(); i += 4) {
                uint32_t v = uint32_t(mf[i]) | (uint32_t(mf[i + 1]) << 8)
                        | (uint32_t(mf[i + 2]) << 16) | (uint32_t(mf[i + 3]) << 24);
                m_miniFat.push_back(v);
            }
        }
        if (m_entries[0].size > 0)
            m_miniStream = readChain(m_entries[0].startSector, m_entries[0].size);
        m_valid = true;
    }

    std::vector<uint8_t> m_data;
    size_t m_sectorSize = 512;
    size_t m_miniSectorSize = 64;
    uint32_t m_miniCutoff = 4096;
    std::vector<uint32_t> m_fat;
    std::vector<uint32_t> m_miniFat;
    std::vector<uint8_t> m_miniStream;
    std::vector<Entry> m_entries;
    bool m_valid = false;
};

bool convertLegacyDoc(const std::string& path, const std::string& outputPdf)
{
    std::ifstream in(path, std::ios::binary);
    if (!in)
        return false;
    std::string head(64, '\0');
    in.read(head.data(), 64);
    const size_t n = size_t(in.gcount());
    head.resize(n);
    in.close();

    if (head.starts_with("PK\x03\x04"))
        return convertDocx(path, outputPdf);
    if (head.starts_with("{\\rtf")) {
        std::ifstream full(path, std::ios::binary);
        std::ostringstream ss;
        ss << full.rdbuf();
        return convertRtfBytes(ss.str(), outputPdf);
    }

    Ole2File ole(path);
    if (!ole.isValid())
        return false;
    const auto wdOpt = ole.stream("WordDocument");
    if (!wdOpt || wdOpt->size() < 512)
        return false;
    const auto& wd = *wdOpt;
    auto u16 = [&](const std::vector<uint8_t>& buf, size_t off) -> uint16_t {
        return off + 2 <= buf.size() ? uint16_t(buf[off]) | (uint16_t(buf[off + 1]) << 8) : 0;
    };
    auto u32 = [&](const std::vector<uint8_t>& buf, size_t off) -> uint32_t {
        return off + 4 <= buf.size()
                ? uint32_t(buf[off]) | (uint32_t(buf[off + 1]) << 8)
                        | (uint32_t(buf[off + 2]) << 16) | (uint32_t(buf[off + 3]) << 24)
                : 0;
    };

    const uint16_t flags = u16(wd, 0x0A);
    const char* tableName = (flags & 0x0200) ? "1Table" : "0Table";
    const auto tableOpt = ole.stream(tableName);

    std::string fullText;
    // Try extracting via Piece Table (Clx) in 0Table/1Table.
    if (tableOpt && wd.size() >= 0x1A6) {
        const auto& tbl = *tableOpt;
        const uint32_t fcClx = u32(wd, 0x1A2);
        const uint32_t lcbClx = u32(wd, 0x1A6);
        if (fcClx + lcbClx <= tbl.size() && lcbClx > 5) {
            size_t pos = fcClx;
            const size_t clxEnd = fcClx + lcbClx;
            while (pos < clxEnd && tbl[pos] == 0x01) {
                if (pos + 3 > clxEnd)
                    break;
                uint16_t cbGrpprl = u16(tbl, pos + 1);
                pos += 3 + cbGrpprl;
            }
            if (pos + 5 <= clxEnd && tbl[pos] == 0x02) {
                uint32_t lcbPcdt = u32(tbl, pos + 1);
                size_t pcdPos = pos + 5;
                if (pcdPos + lcbPcdt <= clxEnd && lcbPcdt >= 12) {
                    const uint32_t pieceCount = (lcbPcdt - 4) / 12;
                    const size_t pcdBase = pcdPos + size_t(pieceCount + 1) * 4;
                    for (uint32_t i = 0; i < pieceCount; ++i) {
                        uint32_t cpStart = u32(tbl, pcdPos + size_t(i) * 4);
                        uint32_t cpEnd = u32(tbl, pcdPos + size_t(i + 1) * 4);
                        if (cpEnd <= cpStart)
                            continue;
                        uint32_t chars = cpEnd - cpStart;
                        uint32_t fcCompressed = u32(tbl, pcdBase + size_t(i) * 8 + 2);
                        const bool isAnsi = (fcCompressed & 0x40000000u) != 0;
                        uint32_t fc = fcCompressed & 0x3FFFFFFFu;
                        if (isAnsi) {
                            fc /= 2;
                            if (fc + chars <= wd.size())
                                fullText += cp1252ToUtf8(wd.data() + fc, chars);
                        } else {
                            if (fc + chars * 2 <= wd.size())
                                fullText += utf16LeToUtf8(wd.data() + fc, chars * 2);
                        }
                    }
                }
            }
        }
    }

    if (fullText.empty()) {
        // Fallback: read ccpText range directly after fcMin.
        const uint32_t fcMin = u32(wd, 0x18);
        const uint32_t ccpText = u32(wd, 0x4C);
        if (fcMin > 0 && ccpText > 0 && fcMin + ccpText <= wd.size())
            fullText = cp1252ToUtf8(wd.data() + fcMin, ccpText);
    }

    if (fullText.empty())
        return false;

    std::vector<DocBlock> blocks;
    std::istringstream ss(fullText);
    std::string line;
    while (std::getline(ss, line)) {
        DocBlock b;
        b.kind = DocBlock::Paragraph;
        b.runs.push_back({line.empty() ? " " : line, 11.0, false, false, false, Color::rgb(0x1F242D)});
        blocks.push_back(std::move(b));
    }
    return renderBlocksToPdf(blocks, outputPdf);
}

bool convertLegacyPpt(const std::string& path, const std::string& outputPdf)
{
    std::ifstream in(path, std::ios::binary);
    if (!in)
        return false;
    std::string head(8, '\0');
    in.read(head.data(), 8);
    in.close();
    if (head.starts_with("PK\x03\x04"))
        return convertPptx(path, outputPdf);

    Ole2File ole(path);
    if (!ole.isValid())
        return false;
    const auto pptOpt = ole.stream("PowerPoint Document");
    if (!pptOpt || pptOpt->size() < 8)
        return false;
    const auto& buf = *pptOpt;

    auto u16 = [&](size_t off) -> uint16_t {
        return off + 2 <= buf.size() ? uint16_t(buf[off]) | (uint16_t(buf[off + 1]) << 8) : 0;
    };
    auto u32 = [&](size_t off) -> uint32_t {
        return off + 4 <= buf.size()
                ? uint32_t(buf[off]) | (uint32_t(buf[off + 1]) << 8)
                        | (uint32_t(buf[off + 2]) << 16) | (uint32_t(buf[off + 3]) << 24)
                : 0;
    };

    std::vector<std::vector<std::string>> slides;
    std::function<void(size_t, size_t, int)> walkRecords = [&](size_t pos, size_t end, int slideIdx) {
        while (pos + 8 <= end) {
            const uint16_t verInst = u16(pos);
            const uint16_t recVer = verInst & 0x0F;
            const uint16_t recType = u16(pos + 2);
            const uint32_t recLen = u32(pos + 4);
            const size_t body = pos + 8;
            if (body + recLen > end)
                break;

            if (recType == 1006) { // Slide container
                slides.emplace_back();
                const int nextSlide = int(slides.size()) - 1;
                if (recVer == 0x0F)
                    walkRecords(body, body + recLen, nextSlide);
            } else if (recVer == 0x0F) {
                walkRecords(body, body + recLen, slideIdx);
            } else if (recType == 0x0FA0 && slideIdx >= 0) { // TextCharsAtom (UTF-16LE)
                std::string t = trim(utf16LeToUtf8(buf.data() + body, recLen));
                if (!t.empty())
                    slides[size_t(slideIdx)].push_back(std::move(t));
            } else if (recType == 0x0FA8 && slideIdx >= 0) { // TextBytesAtom (CP1252)
                std::string t = trim(cp1252ToUtf8(buf.data() + body, recLen));
                if (!t.empty())
                    slides[size_t(slideIdx)].push_back(std::move(t));
            }
            pos = body + recLen;
        }
    };
    walkRecords(0, buf.size(), -1);

    // Filter out completely empty slide records.
    std::erase_if(slides, [](const auto& s) { return s.empty(); });
    if (slides.empty())
        return false;

    constexpr double kSlideW = 960.0;
    constexpr double kSlideH = 540.0;
    PdfCanvas canvas(outputPdf, kSlideW, kSlideH);
    if (!canvas.ok())
        return false;

    for (size_t i = 0; i < slides.size(); ++i) {
        canvas.startPage(kSlideW, kSlideH);
        canvas.fillRect(0, 0, kSlideW, kSlideH, Color {255, 255, 255, 255});
        canvas.fillRect(0, 0, kSlideW, 8, Color::rgb(0xEA580C));
        double y = 48.0;
        for (size_t j = 0; j < slides[i].size(); ++j) {
            const bool isTitle = j == 0;
            const double sz = isTitle ? 26.0 : 16.0;
            auto lines = canvas.wrapRuns({{slides[i][j], sz, isTitle, false, false, Color::rgb(0x1E293B)}},
                                         kSlideW - 112.0);
            for (const auto& wl : lines) {
                if (y + sz * 1.4 > kSlideH - 40.0)
                    break;
                canvas.drawWrappedLine(wl, 56.0, kSlideW - 112.0, y + sz * 0.9, HAlign::Left);
                y += sz * 1.38;
            }
            y += isTitle ? 18.0 : 10.0;
        }
        canvas.drawText(kSlideW - 60.0, kSlideH - 14.0,
                        std::to_string(i + 1) + " / " + std::to_string(slides.size()),
                        10.0, Color::rgb(0x64748B));
    }
    canvas.finish();
    return canvas.ok();
}

// --- Optional LibreOffice External Converter ---

std::string findLibreOffice()
{
    for (const char* name : {"soffice", "libreoffice"}) {
        std::string found = cutefish::base::paths::findExecutable(name);
        if (!found.empty())
            return found;
    }
    return {};
}

bool tryLibreOffice(const std::string& sourcePath, const std::string& outputPdf)
{
    const std::string bin = findLibreOffice();
    if (bin.empty())
        return false;

    static std::atomic<uint64_t> seq {0};
    const fs::path tmpDir = fs::temp_directory_path()
            / ("preview-lo-" + std::to_string(getpid()) + "-" + std::to_string(++seq));
    std::error_code ec;
    fs::create_directories(tmpDir, ec);
    const fs::path profileDir = tmpDir / "profile";
    const std::string profileArg = "-env:UserInstallation=file://" + profileDir.string();

    pid_t pid = ::fork();
    if (pid == 0) {
        const char* argv[] = {
            bin.c_str(), "--headless", "--norestore", "--nolockcheck",
            profileArg.c_str(), "--convert-to", "pdf", "--outdir",
            tmpDir.c_str(), sourcePath.c_str(), nullptr
        };
        ::execvp(bin.c_str(), const_cast<char* const*>(argv));
        ::_exit(127);
    }
    if (pid < 0) {
        fs::remove_all(tmpDir, ec);
        return false;
    }

    int status = 0;
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(20);
    bool exited = false;
    while (std::chrono::steady_clock::now() < deadline) {
        pid_t r = ::waitpid(pid, &status, WNOHANG);
        if (r == pid) {
            exited = true;
            break;
        }
        ::poll(nullptr, 0, 50);
    }
    if (!exited) {
        ::kill(pid, SIGKILL);
        ::waitpid(pid, &status, 0);
        fs::remove_all(tmpDir, ec);
        return false;
    }

    const fs::path expected = tmpDir / (fs::path(sourcePath).stem().string() + ".pdf");
    bool ok = WIFEXITED(status) && WEXITSTATUS(status) == 0 && fs::is_regular_file(expected, ec)
            && fs::file_size(expected, ec) > 0;
    if (ok) {
        fs::create_directories(fs::path(outputPdf).parent_path(), ec);
        fs::rename(expected, outputPdf, ec);
        if (ec) {
            ok = fs::copy_file(expected, outputPdf, fs::copy_options::overwrite_existing, ec);
        }
    }
    fs::remove_all(tmpDir, ec);
    return ok;
}

std::string cachePdfPathFor(const std::string& sourcePath, const std::string& cacheRoot)
{
    std::error_code ec;
    const fs::path canonical = fs::weakly_canonical(sourcePath, ec);
    const std::string keyBase = canonical.empty() ? sourcePath : canonical.string();
    const uintmax_t fsize = fs::file_size(sourcePath, ec);
    const auto ftime = fs::last_write_time(sourcePath, ec).time_since_epoch().count();
    const std::string composite = keyBase + "|" + std::to_string(fsize) + "|" + std::to_string(ftime)
            + "|v" + std::to_string(kConverterVersion);
    const size_t h1 = std::hash<std::string> {}(composite);
    const size_t h2 = std::hash<std::string> {}(std::string(composite.rbegin(), composite.rend()));
    char hex[33];
    std::snprintf(hex, sizeof(hex), "%016zx%016zx", h1, h2);

    fs::path dir = cacheRoot.empty()
            ? fs::path(cutefish::base::paths::cacheHome()) / "cutefish-preview" / "docs"
            : fs::path(cacheRoot);
    fs::create_directories(dir, ec);
    return (dir / (std::string(hex) + ".pdf")).string();
}

} // namespace

bool DocConverter::isConvertibleDocument(const std::string& path)
{
    const std::string ext = lowerExt(path);
    return ext == ".doc" || ext == ".docx" || ext == ".ppt" || ext == ".pptx" || ext == ".xlsx"
            || ext == ".odt" || ext == ".odp" || ext == ".ods" || ext == ".rtf";
}

bool DocConverter::isPdfOrDocument(const std::string& path)
{
    return lowerExt(path) == ".pdf" || isConvertibleDocument(path);
}

std::string DocConverter::shortBadge(const std::string& path)
{
    std::string ext = lowerExt(path);
    if (!ext.empty() && ext[0] == '.')
        ext.erase(0, 1);
    for (char& c : ext)
        c = char(std::toupper(static_cast<unsigned char>(c)));
    return ext.empty() ? std::string("DOC") : ext;
}

Color DocConverter::badgeColor(const std::string& path)
{
    const std::string ext = lowerExt(path);
    if (ext == ".pdf")
        return Color::rgb(0xDC2626);
    if (ext == ".doc" || ext == ".docx" || ext == ".odt" || ext == ".rtf")
        return Color::rgb(0x2563EB);
    if (ext == ".ppt" || ext == ".pptx" || ext == ".odp")
        return Color::rgb(0xEA580C);
    if (ext == ".xlsx" || ext == ".ods")
        return Color::rgb(0x16A34A);
    return Color::rgb(0x64748B);
}

bool DocConverter::convertNativeToPdf(const std::string& sourcePath, const std::string& outputPdfPath)
{
    const std::string ext = lowerExt(sourcePath);
    if (ext == ".docx")
        return convertDocx(sourcePath, outputPdfPath);
    if (ext == ".pptx")
        return convertPptx(sourcePath, outputPdfPath);
    if (ext == ".xlsx")
        return convertXlsx(sourcePath, outputPdfPath);
    if (ext == ".odt" || ext == ".odp" || ext == ".ods")
        return convertOdf(sourcePath, ext, outputPdfPath);
    if (ext == ".rtf") {
        std::ifstream in(sourcePath, std::ios::binary);
        if (!in)
            return false;
        std::ostringstream ss;
        ss << in.rdbuf();
        return convertRtfBytes(ss.str(), outputPdfPath);
    }
    if (ext == ".doc")
        return convertLegacyDoc(sourcePath, outputPdfPath);
    if (ext == ".ppt")
        return convertLegacyPpt(sourcePath, outputPdfPath);
    return false;
}

DocConverter::Result DocConverter::convertToPdf(const std::string& sourcePath, const std::string& cacheRoot)
{
    Result res;
    std::error_code ec;
    if (!fs::is_regular_file(sourcePath, ec)) {
        res.error = "File not found";
        return res;
    }
    const std::string outPdf = cachePdfPathFor(sourcePath, cacheRoot);
    if (fs::is_regular_file(outPdf, ec) && fs::file_size(outPdf, ec) > 0) {
        res.ok = true;
        res.pdfPath = outPdf;
        return res;
    }
    const std::string tmpPdf = outPdf + ".tmp." + std::to_string(getpid());
    bool ok = false;
    const std::string ext = lowerExt(sourcePath);
    // Prefer LibreOffice for legacy binary .doc/.ppt when available, else native C++ converter.
    if ((ext == ".doc" || ext == ".ppt") && tryLibreOffice(sourcePath, tmpPdf))
        ok = true;
    if (!ok)
        ok = convertNativeToPdf(sourcePath, tmpPdf);
    if (!ok && ext != ".doc" && ext != ".ppt")
        ok = tryLibreOffice(sourcePath, tmpPdf);

    if (ok && fs::is_regular_file(tmpPdf, ec) && fs::file_size(tmpPdf, ec) > 0) {
        fs::rename(tmpPdf, outPdf, ec);
        if (ec) {
            fs::copy_file(tmpPdf, outPdf, fs::copy_options::overwrite_existing, ec);
            fs::remove(tmpPdf, ec);
        }
        res.ok = !ec;
        res.pdfPath = outPdf;
        if (ec)
            res.error = ec.message();
        return res;
    }
    fs::remove(tmpPdf, ec);
    res.error = "Could not convert document";
    return res;
}
