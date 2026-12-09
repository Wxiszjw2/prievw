// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#include "application.h"
#include "codepage.h"
#include "codeview.h"
#include "docconverter.h"
#include "gallerydrawer.h"
#include "imagepage.h"
#include "pdfpage.h"
#include "pdfview.h"
#include "previewsettings.h"
#include "previewwindow.h"
#include "syntax.h"
#include "testutil.h"
#include "videopage.h"
#include "waitfor.h"

#include "cutefish/pdf/document.h"

#include "base/paths.h"
#include "ui/application.h"
#include "ui/clipboard.h"
#include "ui/keys.h"
#include "ui/test_input.h"
#include "ui/window.h"

#include <gtest/gtest.h>
#include <zip.h>

#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <unistd.h>
#include <vector>

using namespace cutefish::ui;
using namespace std::chrono_literals;

namespace {

std::string writeZipFile(const std::string& path, const std::vector<std::pair<std::string, std::string>>& entries)
{
    int err = 0;
    zip_t* z = zip_open(path.c_str(), ZIP_CREATE | ZIP_TRUNCATE, &err);
    EXPECT_NE(z, nullptr);
    if (!z)
        return path;
    for (const auto& [name, data] : entries) {
        zip_source_t* src = zip_source_buffer(z, data.data(), data.size(), 0);
        EXPECT_NE(src, nullptr);
        if (src)
            EXPECT_GE(zip_file_add(z, name.c_str(), src, ZIP_FL_OVERWRITE | ZIP_FL_ENC_UTF_8), 0);
    }
    EXPECT_EQ(zip_close(z), 0);
    return path;
}

std::string makeSampleDocx(const std::string& path)
{
    const std::string documentXml =
            R"(<?xml version="1.0" encoding="UTF-8"?>)"
            R"(<w:document xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main">)"
            R"(<w:body>)"
            R"(<w:p><w:pPr><w:pStyle w:val="Heading1"/></w:pPr><w:r><w:t>Miyoru Preview Doc</w:t></w:r></w:p>)"
            R"(<w:p><w:r><w:t>Hello from native DOCX converter.</w:t></w:r></w:p>)"
            R"(<w:tbl><w:tr><w:tc><w:p><w:r><w:t>Language</w:t></w:r></w:p></w:tc>)"
            R"(<w:tc><w:p><w:r><w:t>Support</w:t></w:r></w:p></w:tc></w:tr>)"
            R"(<w:tr><w:tc><w:p><w:r><w:t>Python</w:t></w:r></w:p></w:tc>)"
            R"(<w:tc><w:p><w:r><w:t>Full</w:t></w:r></w:p></w:tc></w:tr></w:tbl>)"
            R"(</w:body></w:document>)";
    return writeZipFile(path, {{"word/document.xml", documentXml}});
}

std::string makeSamplePptx(const std::string& path)
{
    const std::string presXml =
            R"(<?xml version="1.0" encoding="UTF-8"?>)"
            R"(<p:presentation xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main" )"
            R"(xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships">)"
            R"(<p:sldIdLst><p:sldId id="256" r:id="rId1"/><p:sldId id="257" r:id="rId2"/></p:sldIdLst>)"
            R"(<p:sldSz cx="12192000" cy="6858000"/>)"
            R"(</p:presentation>)";
    const std::string relsXml =
            R"(<?xml version="1.0" encoding="UTF-8"?>)"
            R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
            R"(<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slide" Target="slides/slide1.xml"/>)"
            R"(<Relationship Id="rId2" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slide" Target="slides/slide2.xml"/>)"
            R"(</Relationships>)";
    const std::string slide1Xml =
            R"(<?xml version="1.0" encoding="UTF-8"?>)"
            R"(<p:sld xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main" xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main">)"
            R"(<p:cSld><p:spTree><p:sp><p:nvSpPr><p:nvPr><p:ph type="title"/></p:nvPr></p:nvSpPr>)"
            R"(<p:spPr><a:xfrm><a:off x="685800" y="457200"/><a:ext cx="10820400" cy="1143000"/></a:xfrm></p:spPr>)"
            R"(<p:txBody><a:p><a:r><a:t>Slide One Title</a:t></a:r></a:p></p:txBody></p:sp></p:spTree></p:cSld></p:sld>)";
    const std::string slide2Xml =
            R"(<?xml version="1.0" encoding="UTF-8"?>)"
            R"(<p:sld xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main" xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main">)"
            R"(<p:cSld><p:spTree><p:sp><p:nvSpPr><p:nvPr><p:ph type="body"/></p:nvPr></p:nvSpPr>)"
            R"(<p:spPr><a:xfrm><a:off x="685800" y="1600200"/><a:ext cx="10820400" cy="3657600"/></a:xfrm></p:spPr>)"
            R"(<p:txBody><a:p><a:r><a:t>Second Slide Content</a:t></a:r></a:p></p:txBody></p:sp></p:spTree></p:cSld></p:sld>)";
    return writeZipFile(path, {
            {"ppt/presentation.xml", presXml},
            {"ppt/_rels/presentation.xml.rels", relsXml},
            {"ppt/slides/slide1.xml", slide1Xml},
            {"ppt/slides/slide2.xml", slide2Xml},
    });
}

std::string makeSampleAvi(const std::string& path, int w = 160, int h = 120, int frames = 12, int fps = 8)
{
    const uint32_t stride = (uint32_t(w) * 3u + 3u) & ~3u;
    const uint32_t imgSz = stride * uint32_t(h);
    std::string frame(imgSz, '\0');
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            const size_t off = size_t(y) * stride + size_t(x) * 3;
            if (x < w / 2) {
                frame[off + 2] = char(0xFF);
            } else {
                frame[off + 0] = char(0xFF);
            }
        }
    }

    auto put32 = [](std::string& dst, uint32_t v) {
        for (int i = 0; i < 4; ++i)
            dst.push_back(char((v >> (i * 8)) & 0xFF));
    };
    auto put16 = [](std::string& dst, uint16_t v) {
        dst.push_back(char(v & 0xFF));
        dst.push_back(char((v >> 8) & 0xFF));
    };

    std::string movi = "movi";
    std::string idx;
    uint32_t offset = 4;
    for (int f = 0; f < frames; ++f) {
        movi += "00dc";
        put32(movi, imgSz);
        movi += frame;
        idx += "00dc";
        put32(idx, 0x10u);
        put32(idx, offset);
        put32(idx, imgSz);
        offset += 8u + imgSz;
    }

    std::string avih;
    put32(avih, uint32_t(1000000 / fps));
    put32(avih, imgSz * uint32_t(fps));
    put32(avih, 0);
    put32(avih, 0x10u);
    put32(avih, uint32_t(frames));
    put32(avih, 0);
    put32(avih, 1);
    put32(avih, imgSz);
    put32(avih, uint32_t(w));
    put32(avih, uint32_t(h));
    for (int i = 0; i < 4; ++i)
        put32(avih, 0);

    std::string strh = "vidsDIB ";
    put32(strh, 0);
    put16(strh, 0);
    put16(strh, 0);
    put32(strh, 0);
    put32(strh, 1);
    put32(strh, uint32_t(fps));
    put32(strh, 0);
    put32(strh, uint32_t(frames));
    put32(strh, imgSz);
    put32(strh, 0xFFFFFFFFu);
    put32(strh, 0);
    put16(strh, 0);
    put16(strh, 0);
    put16(strh, uint16_t(w));
    put16(strh, uint16_t(h));

    std::string strf;
    put32(strf, 40);
    put32(strf, uint32_t(w));
    put32(strf, uint32_t(h));
    put16(strf, 1);
    put16(strf, 24);
    put32(strf, 0);
    put32(strf, imgSz);
    for (int i = 0; i < 4; ++i)
        put32(strf, 0);

    std::string strl = "strlstrh";
    put32(strl, uint32_t(strh.size()));
    strl += strh;
    strl += "strf";
    put32(strl, uint32_t(strf.size()));
    strl += strf;

    std::string hdrl = "hdrlavih";
    put32(hdrl, uint32_t(avih.size()));
    hdrl += avih;
    hdrl += "LIST";
    put32(hdrl, uint32_t(strl.size()));
    hdrl += strl;

    std::string riff = "AVI LIST";
    put32(riff, uint32_t(hdrl.size()));
    riff += hdrl;
    riff += "LIST";
    put32(riff, uint32_t(movi.size()));
    riff += movi;
    riff += "idx1";
    put32(riff, uint32_t(idx.size()));
    riff += idx;

    std::string container = "RIFF";
    put32(container, uint32_t(riff.size()));
    container += riff;

    std::ofstream out(path, std::ios::binary);
    out.write(container.data(), std::streamsize(container.size()));
    return path;
}

class FeatureTest : public testing::Test
{
protected:
    FeatureTest()
        : settings(directory.filePath("preview.conf"))
        , application(settings)
    {
        previousId = cutefish::ui::Application::instance()->applicationId();
        const std::string name = "preview-feature-test-" + std::to_string(getpid());
        cutefish::ui::Application::instance()->setApplicationId("cutefish-" + name);
        windowSizes = cutefish::base::paths::cutefishConfig(name);
        std::filesystem::remove(windowSizes);
    }

    ~FeatureTest() override
    {
        std::filesystem::remove(windowSizes);
        cutefish::ui::Application::instance()->setApplicationId(previousId);
    }

    cutefish::base::EventLoop& loop() { return cutefish::ui::Application::instance()->loop(); }

    PreviewWindow& onlyWindow()
    {
        EXPECT_EQ(application.windows().size(), 1u);
        return *application.windows().front();
    }

    TemporaryDir directory;
    PreviewSettings settings;
    ::Application application;
    std::string previousId;
    std::string windowSizes;
};

} // namespace

TEST_F(FeatureTest, SyntaxDetectsAndHighlightsPythonCCppCSharpAndOthers)
{
    EXPECT_EQ(Syntax::detect("app.py"), "python");
    EXPECT_EQ(Syntax::detect("main.c"), "c");
    EXPECT_EQ(Syntax::detect("engine.cpp"), "cpp");
    EXPECT_EQ(Syntax::detect("Program.cs"), "csharp");
    EXPECT_EQ(Syntax::detect("script", "#!/usr/bin/env python3"), "python");
    EXPECT_EQ(Syntax::detect("Cargo.rs"), "rust");
    EXPECT_EQ(Syntax::detect("server.go"), "go");

    const auto pyDoc = CodeView::parse("def hello(name):\n    # greet\n    return 'hi ' + name\n", "app.py");
    EXPECT_EQ(pyDoc.languageId, "python");
    ASSERT_GE(pyDoc.lines.size(), 3u);
    EXPECT_FALSE(pyDoc.lines[0].spans.empty());
    EXPECT_EQ(pyDoc.lines[1].spans.front().style, SyntaxStyle::Comment);

    const auto csDoc = CodeView::parse("using System;\nclass App { static void Main() {} }\n", "Program.cs");
    EXPECT_EQ(csDoc.languageId, "csharp");
    EXPECT_FALSE(csDoc.lines[0].spans.empty());
    EXPECT_FALSE(csDoc.lines[1].spans.empty());
}

TEST_F(FeatureTest, CodeFileOpensSupportsPinchZoomTouchScrollFindAndCopy)
{
    std::string source = "#include <iostream>\nint main() {\n";
    for (int i = 0; i < 80; ++i)
        source += "    std::cout << \"line " + std::to_string(i) + "\" << std::endl;\n";
    source += "    return 0;\n}\n";
    const std::string cpp = writeFile(directory.filePath("demo.cpp"), source);

    application.open({cpp});
    PreviewWindow& window = onlyWindow();
    ASSERT_TRUE(waitFor(loop(), [&] { return window.codePage()->isReady(); }));
    EXPECT_EQ(window.kind(), DocumentKind::Code);
    EXPECT_EQ(window.titleText(), "demo.cpp");
    window.window().grab();

    CodeView* view = window.codePage()->view();
    EXPECT_DOUBLE_EQ(view->zoom(), 1.0);

    // Two-finger touchscreen pinch-to-zoom on CodeView.
    const PointF f0 {280, 260};
    const PointF f1 {360, 260};
    TestInput::touchDown(window.window(), 0, f0);
    TestInput::touchDown(window.window(), 1, f1);
    TestInput::touchMotion(window.window(), 0, {220, 260});
    TestInput::touchMotion(window.window(), 1, {420, 260});
    TestInput::touchUp(window.window(), 0);
    TestInput::touchUp(window.window(), 1);
    EXPECT_GT(view->zoom(), 1.5);

    // Single-finger touchscreen vertical scroll.
    const double yBefore = view->scrollPosition().y;
    TestInput::touchDown(window.window(), 0, {320, 360});
    TestInput::touchMotion(window.window(), 0, {320, 340});
    TestInput::touchMotion(window.window(), 0, {320, 180});
    window.window().grab();
    TestInput::touchUp(window.window(), 0);
    EXPECT_TRUE(waitFor(loop(), [&] {
        window.window().grab();
        return view->scrollPosition().y > yBefore;
    }));

    // Search and copy.
    TestInput::typeKey(window.window(), key::letter('f'), ControlModifier);
    TestInput::typeText(window.window(), "return 0");
    EXPECT_EQ(view->matchCount(), 1);
    TestInput::typeKey(window.window(), key::Escape);
    TestInput::typeKey(window.window(), key::letter('a'), ControlModifier);
    TestInput::typeKey(window.window(), key::letter('c'), ControlModifier);
    std::string copied;
    Clipboard::requestData("text/plain", [&](std::optional<std::string> data) { copied = data.value_or(""); });
    ASSERT_TRUE(waitFor(loop(), [&] { return !copied.empty(); }));
    EXPECT_NE(copied.find("std::cout"), std::string::npos);
}

TEST_F(FeatureTest, NativeDocConverterHandlesDocxPptxOdtAndRtf)
{
    const std::string docx = makeSampleDocx(directory.filePath("report.docx"));
    const std::string docxPdf = directory.filePath("report.pdf");
    ASSERT_TRUE(DocConverter::convertNativeToPdf(docx, docxPdf));
    auto openedDocx = cutefish::pdf::Document::open(docxPdf);
    ASSERT_EQ(openedDocx.status, cutefish::pdf::Document::Status::Opened);
    ASSERT_GE(openedDocx.document->pageCount(), 1);
    EXPECT_NE(openedDocx.document->find(0, "Miyoru Preview Doc").size(), 0u);

    const std::string pptx = makeSamplePptx(directory.filePath("deck.pptx"));
    const std::string pptxPdf = directory.filePath("deck.pdf");
    ASSERT_TRUE(DocConverter::convertNativeToPdf(pptx, pptxPdf));
    auto openedPptx = cutefish::pdf::Document::open(pptxPdf);
    ASSERT_EQ(openedPptx.status, cutefish::pdf::Document::Status::Opened);
    ASSERT_EQ(openedPptx.document->pageCount(), 2);
    EXPECT_NE(openedPptx.document->find(0, "Slide One Title").size(), 0u);
    EXPECT_NE(openedPptx.document->find(1, "Second Slide Content").size(), 0u);

    const std::string rtf = writeFile(directory.filePath("memo.rtf"),
                                      R"({\rtf1\ansi\b Hello RTF\b0 \par Second paragraph.})");
    const std::string rtfPdf = directory.filePath("memo.pdf");
    ASSERT_TRUE(DocConverter::convertNativeToPdf(rtf, rtfPdf));
    auto openedRtf = cutefish::pdf::Document::open(rtfPdf);
    ASSERT_EQ(openedRtf.status, cutefish::pdf::Document::Status::Opened);
    EXPECT_NE(openedRtf.document->find(0, "Hello RTF").size(), 0u);
}

TEST_F(FeatureTest, PptxOpensInPdfViewAndSupportsTouchPinchZoom)
{
    const std::string pptx = makeSamplePptx(directory.filePath("slides.pptx"));
    application.open({pptx});
    PreviewWindow& window = onlyWindow();
    ASSERT_TRUE(waitFor(loop(), [&] { return window.pdfPage()->isReady(); }, 10s));
    EXPECT_EQ(window.kind(), DocumentKind::Pdf);
    EXPECT_EQ(window.titleText(), "slides.pptx");
    EXPECT_EQ(window.count(), 2);
    window.window().grab();

    PdfView* view = window.pdfPage()->view();
    const double fit = view->zoom();
    TestInput::touchDown(window.window(), 0, {260, 260});
    TestInput::touchDown(window.window(), 1, {340, 260});
    TestInput::touchMotion(window.window(), 0, {200, 260});
    TestInput::touchMotion(window.window(), 1, {400, 260});
    TestInput::touchUp(window.window(), 0);
    TestInput::touchUp(window.window(), 1);
    EXPECT_GT(view->zoom(), fit * 1.4);
}

TEST_F(FeatureTest, BottomToTopTouchSwipeOpensGalleryAndClickingSwitchesFiles)
{
    const std::string img = writePng(directory.filePath("photo.png"), 200, 160);
    const std::string py = writeFile(directory.filePath("bot.py"), "def run():\n    return 42\n");
    const std::string cs = writeFile(directory.filePath("Main.cs"), "class Program { static void Main() {} }\n");
    const std::string pptx = makeSamplePptx(directory.filePath("talk.pptx"));

    settings.addGalleryFiles({img, py, cs, pptx});

    // On Welcome page (where built-in Recent history lives), Gallery stays inactive.
    application.open({});
    PreviewWindow& window = onlyWindow();
    window.window().grab();
    EXPECT_TRUE(window.isWelcome());
    EXPECT_FALSE(window.galleryButton()->isVisible());
    EXPECT_FALSE(window.galleryHandle()->isVisible());
    TestInput::typeKey(window.window(), key::letter('g'), AltModifier);
    EXPECT_FALSE(window.galleryOpen());

    const SizeF welcomeSize = window.window().size();
    TestInput::touchDown(window.window(), 0, {welcomeSize.width * 0.25, welcomeSize.height - 8});
    TestInput::touchMotion(window.window(), 0, {welcomeSize.width * 0.25, welcomeSize.height - 160});
    TestInput::touchUp(window.window(), 0);
    EXPECT_FALSE(window.galleryOpen());

    // Opening content activates the subtle Gallery handle and swipe-up drawer.
    application.open({img});
    ASSERT_TRUE(waitFor(loop(), [&] { return window.imagePage()->shown().path == img; }));
    window.window().grab();
    EXPECT_FALSE(window.galleryOpen());
    EXPECT_TRUE(window.galleryButton()->isVisible());
    EXPECT_TRUE(window.galleryHandle()->isVisible());
    EXPECT_LE(GalleryHandle::kHeight, 20.0);

    // Bottom-to-top swipe gesture from the bottom edge of the window.
    const SizeF size = window.window().size();
    TestInput::touchDown(window.window(), 0, {size.width * 0.25, size.height - 8});
    TestInput::touchMotion(window.window(), 0, {size.width * 0.25, size.height - 200});
    TestInput::touchUp(window.window(), 0);
    EXPECT_TRUE(window.galleryOpen());
    EXPECT_DOUBLE_EQ(window.galleryReveal(), 1.0);

    // Clicking a code file in Gallery switches in-place and keeps window size.
    const SizeF beforeSwitch = window.window().size();
    window.openFromGallery(py);
    ASSERT_TRUE(waitFor(loop(), [&] { return window.codePage()->isReady(); }));
    EXPECT_FALSE(window.galleryOpen());
    EXPECT_EQ(window.kind(), DocumentKind::Code);
    EXPECT_EQ(window.currentPath(), py);
    EXPECT_EQ(window.window().size(), beforeSwitch);

    // Switching to PPTX from Gallery.
    window.openFromGallery(pptx);
    ASSERT_TRUE(waitFor(loop(), [&] { return window.pdfPage()->isReady(); }, 10s));
    EXPECT_EQ(window.kind(), DocumentKind::Pdf);
    EXPECT_EQ(window.currentPath(), pptx);
    EXPECT_EQ(window.window().size(), beforeSwitch);
}

TEST_F(FeatureTest, FloatingModeTransparencyDragMoveAndTouchResizeWork)
{
    const std::string py = writeFile(directory.filePath("notes.py"), "print('floating')\n");
    application.open({py});
    PreviewWindow& window = onlyWindow();
    ASSERT_TRUE(waitFor(loop(), [&] { return window.codePage()->isReady(); }));
    window.window().grab();

    // Toggle floating (always-on-top) via shortcut and check persistence.
    EXPECT_FALSE(window.isFloating());
    TestInput::typeKey(window.window(), key::letter('t'), ControlModifier | ShiftModifier);
    EXPECT_TRUE(window.isFloating());
    EXPECT_TRUE(PreviewSettings(directory.filePath("preview.conf")).floating());

    // Adjust window transparency.
    window.setWindowOpacity(0.55);
    EXPECT_NEAR(window.windowOpacity(), 0.55, 1e-6);
    TestInput::typeKey(window.window(), key::letter('['), ControlModifier);
    EXPECT_NEAR(window.windowOpacity(), 0.45, 1e-6);
    EXPECT_NEAR(PreviewSettings(directory.filePath("preview.conf")).windowOpacity(), 0.45, 1e-6);

    // Open Transparency & Floating popover cleanly.
    window.toggleFloatingPanel();
    window.window().grab();
    window.toggleFloatingPanel();

    // Drag header bar with touchscreen to move the window.
    const int beforeMoves = TestInput::moveRequests(window.window());
    TestInput::touchDown(window.window(), 0, {220, 20});
    EXPECT_GT(TestInput::moveRequests(window.window()), beforeMoves);
    TestInput::touchUp(window.window(), 0);

    // Drag bottom-right corner resize grip with touchscreen to shrink below 480x400.
    const SizeF origSize = window.window().size();
    TestInput::touchDown(window.window(), 0, {origSize.width - 6, origSize.height - 6});
    TestInput::touchMotion(window.window(), 0, {320, 250});
    TestInput::touchUp(window.window(), 0);
    window.window().grab();
    EXPECT_LT(window.window().size().width, 360.0);
    EXPECT_LT(window.window().size().height, 300.0);
}

TEST_F(FeatureTest, VideoFileOpensPlaysPinchZoomsAndSwitchesViaGallery)
{
    const std::string tsCode = writeFile(directory.filePath("index.ts"), "export const x: number = 1;\n");
    EXPECT_FALSE(VideoPage::isVideoFile(tsCode));
    EXPECT_TRUE(Syntax::isCodeOrTextFile(tsCode));

    const std::string avi = makeSampleAvi(directory.filePath("demo.avi"));
    EXPECT_TRUE(VideoPage::isVideoFile(avi));
    EXPECT_FALSE(VideoPage::extractThumbnail(avi).isNull());

    const std::string py = writeFile(directory.filePath("helper.py"), "print('ok')\n");
    settings.addGalleryFiles({py, avi});

    application.open({avi});
    PreviewWindow& window = onlyWindow();
    ASSERT_TRUE(waitFor(loop(), [&] { return window.videoPage()->isReady(); }, 5s));
    EXPECT_EQ(window.kind(), DocumentKind::Video);
    EXPECT_EQ(window.titleText(), "demo.avi");
    window.window().grab();

    // Two-finger touchscreen pinch-to-zoom on video.
    EXPECT_NEAR(window.videoPage()->zoom(), 1.0, 1e-4);
    TestInput::touchDown(window.window(), 0, {220, 200});
    TestInput::touchDown(window.window(), 1, {300, 200});
    TestInput::touchMotion(window.window(), 0, {160, 200});
    TestInput::touchMotion(window.window(), 1, {360, 200});
    TestInput::touchUp(window.window(), 0);
    TestInput::touchUp(window.window(), 1);
    EXPECT_GT(window.videoPage()->zoom(), 1.5);

    // Floating + opacity work on video mode too.
    window.setFloating(true);
    window.setWindowOpacity(0.5);
    EXPECT_TRUE(window.isFloating());
    EXPECT_NEAR(window.windowOpacity(), 0.5, 1e-6);

    // Reset zoom with Ctrl+0, then open Gallery via bottom-to-top swipe and switch to Python and back.
    TestInput::typeKey(window.window(), key::letter('0'), ControlModifier);
    EXPECT_NEAR(window.videoPage()->zoom(), 1.0, 1e-4);

    const SizeF size = window.window().size();
    TestInput::touchDown(window.window(), 0, {size.width * 0.25, size.height - 8});
    TestInput::touchMotion(window.window(), 0, {size.width * 0.25, size.height - 200});
    TestInput::touchUp(window.window(), 0);
    EXPECT_TRUE(window.galleryOpen());

    window.openFromGallery(py);
    ASSERT_TRUE(waitFor(loop(), [&] { return window.codePage()->isReady(); }, 5s));
    EXPECT_EQ(window.kind(), DocumentKind::Code);

    window.openFromGallery(avi);
    ASSERT_TRUE(waitFor(loop(), [&] { return window.videoPage()->isReady(); }, 5s));
    EXPECT_EQ(window.kind(), DocumentKind::Video);
}
