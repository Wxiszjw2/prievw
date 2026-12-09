// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#include "previewwindow.h"
#include "application.h"
#include "codepage.h"
#include "codeview.h"
#include "docconverter.h"
#include "floatingpanel.h"
#include "gallerydrawer.h"
#include "imagepage.h"
#include "imagesequence.h"
#include "pdfdocument.h"
#include "pdfpage.h"
#include "pdfview.h"
#include "player.h"
#include "previewroot.h"
#include "rotation.h"
#include "shortcutsdialog.h"
#include "sidebar.h"
#include "syntax.h"
#include "turnsaver.h"
#include "videopage.h"
#include "welcomepage.h"

#include "cutefish/files/task.h"
#include "cutefish/files/url.h"

#include "base/event_loop.h"
#include "base/file.h"
#include "base/i18n.h"
#include "base/url.h"
#include "ui/about_dialog.h"
#include "ui/animation.h"
#include "ui/application.h"
#include "ui/clipboard.h"
#include "ui/color_provider.h"
#include "ui/file_chooser.h"
#include "ui/header_button.h"
#include "ui/image.h"
#include "ui/label.h"
#include "ui/menu.h"
#include "ui/theme.h"
#include "ui/toast.h"
#include "ui/window.h"
#include "ui/window_header.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <optional>
#include <utility>

using namespace cutefish;
using namespace std::chrono_literals;
using cutefish::i18n::format;
using cutefish::i18n::tr;

// The terminal's default window shape, at nine tenths of its size.
static constexpr ui::SizeF kWelcomeSize {684, 405};
static constexpr double kZoomStep = 1.5;

static void addSupportedFilters(ui::FileChooser* chooser)
{
    ui::FileChooser::Filter images;
    images.name = tr("Images");
    images.mimeTypes = ui::imageMimeTypes();

    ui::FileChooser::Filter documents;
    documents.name = tr("Documents (PDF, DOC, PPT, ODT, ODP)");
    documents.patterns = {"*.pdf", "*.doc", "*.docx", "*.ppt", "*.pptx",
                          "*.xlsx", "*.odt", "*.odp", "*.ods", "*.rtf"};

    ui::FileChooser::Filter code;
    code.name = tr("Code & Text Files");
    code.patterns = {"*.py", "*.pyw", "*.pyi", "*.c", "*.h", "*.cpp", "*.cc", "*.cxx", "*.hpp", "*.hh",
                     "*.cs", "*.csx", "*.java", "*.kt", "*.kts", "*.js", "*.jsx", "*.ts", "*.tsx", "*.qml",
                     "*.rs", "*.go", "*.swift", "*.php", "*.rb", "*.lua", "*.dart", "*.sh", "*.bash", "*.zsh",
                     "*.sql", "*.html", "*.htm", "*.css", "*.scss", "*.xml", "*.json", "*.yaml", "*.yml",
                     "*.toml", "*.ini", "*.conf", "*.md", "*.cmake", "*.diff", "*.patch", "*.log", "*.csv", "*.txt"};

    ui::FileChooser::Filter videos;
    videos.name = tr("Videos");
    videos.mimeTypes = VideoPage::supportedMimeTypes();
    videos.patterns = VideoPage::supportedPatterns();

    ui::FileChooser::Filter allSupported;
    allSupported.name = tr("All Supported Files");
    allSupported.mimeTypes = images.mimeTypes;
    allSupported.mimeTypes.insert(allSupported.mimeTypes.end(), videos.mimeTypes.begin(), videos.mimeTypes.end());
    allSupported.patterns = documents.patterns;
    allSupported.patterns.insert(allSupported.patterns.end(), code.patterns.begin(), code.patterns.end());
    allSupported.patterns.insert(allSupported.patterns.end(), videos.patterns.begin(), videos.patterns.end());

    ui::FileChooser::Filter allFiles;
    allFiles.name = tr("All Files");
    allFiles.patterns = {"*"};

    chooser->setFilters({allSupported, documents, code, videos, images, allFiles});
}

PreviewWindow::PreviewWindow(Application& application)
    : m_application(application)
    , m_window(std::make_unique<ui::Window>())
    , m_jump(std::make_unique<PdfRequest>())
{
    m_sidebarWidth = std::clamp(m_application.settings().sidebarWidth(Sidebar::kDefaultWidth), Sidebar::kMinimumWidth,
                                Sidebar::kMaximumWidth);
    m_floating = m_application.settings().floating(false);
    m_windowOpacity = m_application.settings().windowOpacity(1.0);

    m_window->setTitle(tr("Miyoru Preview"));
    m_window->resize({720, 540});
    m_window->setMinimumSize({kInteractiveMinimumWidth, kInteractiveMinimumHeight});
    m_window->setResizeAroundCenter(true);
    m_window->setAlwaysOnTop(m_floating);
    m_window->setOpacity(m_windowOpacity);

    auto root = std::make_unique<Root>(*this);
    m_root = root.get();
    m_window->setContentView(std::move(root));

    m_window->onPointerPressed = [this](ui::PointF position, ui::MouseButton button) {
        if (button != ui::MouseButton::Left) {
            m_bottomEdgeTouch = false;
            return;
        }
        const double h = m_window->size().height;
        m_bottomEdgeTouch = !isWelcome() && !m_galleryOpen && h > 0 && position.y >= h - 40.0;
    };

    m_revealAnimation = std::make_unique<ui::Animation>(m_window.get());
    m_revealAnimation->setDuration(200ms);
    m_revealAnimation->setEasing(ui::Animation::Easing::OutCubic);
    m_revealAnimation->onUpdate = [this](double value) {
        m_sidebarReveal = m_revealFrom + (m_revealTo - m_revealFrom) * value;
        m_root->requestLayout();
        m_root->requestPaint();
    };

    m_galleryAnimation = std::make_unique<ui::Animation>(m_window.get());
    m_galleryAnimation->setDuration(220ms);
    m_galleryAnimation->setEasing(ui::Animation::Easing::OutCubic);
    m_galleryAnimation->onUpdate = [this](double value) {
        m_galleryReveal = m_galleryFrom + (m_galleryTo - m_galleryFrom) * value;
        m_root->requestLayout();
        m_root->requestPaint();
    };

    ImagePage* page = m_root->image;
    page->viewportFor = [this](const ui::ImageInfo& info) { return viewportFor(info); };
    page->onShown = [this] { shown(); };
    page->viewer()->onSwipe = [this](int delta) { step(delta); };
    page->viewer()->onContextMenuRequested = [this](ui::PointF position) { openContextMenu(position); };

    m_root->pdf->onStateChanged = [this] { pdfStateChanged(); };
    m_root->pdf->onDocumentReplaced = [this] { m_root->sidebar->setDocument(nullptr); };
    PdfView* pages = m_root->pdf->view();
    pages->onCurrentPageChanged = [this] { updateHeader(); };
    pages->onContextMenuRequested = [this](ui::PointF position, const std::string& uri) {
        openPdfContextMenu(position, uri);
    };
    pages->onOpenUri = [this](const std::string& uri) { m_application.openUri(uri, m_window.get()); };

    m_root->code->onStateChanged = [this] { codeStateChanged(); };
    m_root->code->view()->onContextMenuRequested = [this](ui::PointF position) { openCodeContextMenu(position); };

    m_root->video->onStateChanged = [this] { videoStateChanged(); };
    m_root->video->onSurfaceChanged = [this] {
        updateBackground();
        m_root->requestPaint();
    };
    m_root->video->onContextMenuRequested = [this](ui::PointF position) { openVideoContextMenu(position); };

    m_root->sidebar->onActivated = [this](int index) { goTo(index); };
    m_root->sidebar->onDestinationActivated = [this](const pdf::Destination& destination) {
        PdfDocument* document = m_root->pdf->document();
        if (!document)
            return;
        *m_jump = document->resolve(destination,
                                    [this](int page, ui::PointF point) { m_root->pdf->view()->goTo(page, point); });
    };

    WelcomePage* welcome = m_root->welcome;
    welcome->onOpen = [this] { openDialog(); };
    welcome->onRecentClicked = [this](const std::string& path) { m_application.open({path}); };
    welcome->onClearRecent = [this] { m_application.settings().clearRecentFiles(); };
    welcome->setRecentFiles(m_application.settings().recentFiles());

    m_subscriptions.push_back(m_application.settings().recentFilesChanged.connect(
            [this] { m_root->welcome->setRecentFiles(m_application.settings().recentFiles()); }));
    m_subscriptions.push_back(m_application.settings().galleryFilesChanged.connect([this] { updateGalleryItems(); }));
    m_subscriptions.push_back(ui::Application::instance()->languageChanged.connect([this] { retranslate(); }));
    m_subscriptions.push_back(m_application.turnSaver().written.connect(
            [this](const std::string& path, int error) { turnWritten(path, error); }));

    m_window->onCloseRequested = [this] { close(); };
    m_window->onActiveChanged = [this] { updateBackground(); };
    m_window->onStatesChanged = [this] {
        const bool fullScreen = isFullScreen();
        ui::WindowHeader* header = m_root->bar->header;
        header->setMinimizeVisible(!fullScreen);
        header->setMaximizeVisible(!fullScreen);
        header->setCloseVisible(!fullScreen);
        poke();
        m_root->requestLayout();
        m_root->requestPaint();
    };

    m_idle.setSingleShot(true);
    m_idle.setInterval(2000ms);
    m_idle.onTimeout = [this] {
        m_pointerActive = false;
        updateChrome();
    };

    updateGalleryItems();
    buildMainMenu();
    bindShortcuts();
    updateBackground();
    updateHeader();
}

PreviewWindow::~PreviewWindow() = default;

ImagePage* PreviewWindow::imagePage() const
{
    return m_root->image;
}

PdfPage* PreviewWindow::pdfPage() const
{
    return m_root->pdf;
}

CodePage* PreviewWindow::codePage() const
{
    return m_root->code;
}

VideoPage* PreviewWindow::videoPage() const
{
    return m_root->video;
}

bool PreviewWindow::videoUsesSurface() const
{
    return m_root->video && m_root->video->usesSurface();
}

Sidebar* PreviewWindow::sidebar() const
{
    return m_root->sidebar;
}

GalleryDrawer* PreviewWindow::galleryDrawer() const
{
    return m_root->gallery;
}

GalleryHandle* PreviewWindow::galleryHandle() const
{
    return m_root->galleryHandle;
}

std::string PreviewWindow::positionText() const
{
    if (m_root->row->showsPage)
        return m_root->row->page->isVisible() ? m_root->row->page->text() : std::string();
    return m_root->row->position->isVisible() ? m_root->row->position->text() : std::string();
}

ui::RectF PreviewWindow::titleGeometry() const
{
    const ui::View* label = m_root->row->title;
    const ui::PointF origin = label->mapToWindow({});
    return {origin.x, origin.y, label->geometry().width, label->geometry().height};
}

ui::RectF PreviewWindow::pageTextGeometry() const
{
    const ui::View* label = m_root->row->page;
    const ui::PointF origin = label->mapToWindow({});
    return {origin.x, origin.y, label->geometry().width, label->geometry().height};
}

double PreviewWindow::titleTextEnd() const
{
    const ui::Label* label = m_root->row->title;
    const std::optional<ui::Label::LineGeometry> line = label->lineGeometry(0);
    return label->mapToWindow({}).x + (line ? line->width : 0);
}

bool PreviewWindow::titleElided() const
{
    return m_root->row->title->isElided();
}

double PreviewWindow::titleBaseline() const
{
    const ui::Label* label = m_root->row->title;
    return label->mapToWindow({}).y + label->baselineOffset();
}

double PreviewWindow::pageTextBaseline() const
{
    const ui::Label* label = m_root->row->page;
    return label->mapToWindow({}).y + label->baselineOffset();
}

ui::View* PreviewWindow::sidebarButton() const
{
    return m_root->row->sidebar;
}

ui::View* PreviewWindow::zoomInButton() const
{
    return m_root->row->zoomIn;
}

ui::View* PreviewWindow::galleryButton() const
{
    return m_root->row->gallery;
}

ui::View* PreviewWindow::pinButton() const
{
    return m_root->row->pin;
}

ui::View* PreviewWindow::opacityButton() const
{
    return m_root->row->opacity;
}

bool PreviewWindow::showsArrows() const
{
    return m_root->row->previous->isVisible();
}

ui::RectF PreviewWindow::previousArrowGeometry() const
{
    const ui::View* arrow = m_root->row->previous;
    const ui::PointF origin = arrow->mapToWindow({});
    return {origin.x, origin.y, arrow->geometry().width, arrow->geometry().height};
}

ui::RectF PreviewWindow::positionGeometry() const
{
    const ui::View* label = m_root->row->position;
    const ui::PointF origin = label->mapToWindow({});
    return {origin.x, origin.y, label->geometry().width, label->geometry().height};
}

std::string PreviewWindow::titleText() const
{
    return m_root->row->title->text();
}

std::string PreviewWindow::currentPath() const
{
    return m_sequence ? m_sequence->currentPath() : std::string();
}

int PreviewWindow::currentIndex() const
{
    if (!m_sequence)
        return -1;
    if (m_kind == DocumentKind::Pdf)
        return m_root->pdf->isReady() ? m_root->pdf->view()->currentPage() : 0;
    if (m_kind == DocumentKind::Code || m_kind == DocumentKind::Video)
        return 0;
    const std::vector<std::string>& paths = m_sequence->paths();
    const auto found = std::find(paths.begin(), paths.end(), m_root->image->shown().path);
    return found == paths.end() ? m_sequence->currentIndex() : int(found - paths.begin());
}

int PreviewWindow::count() const
{
    if (m_sequence && m_kind == DocumentKind::Pdf)
        return m_root->pdf->isReady() ? m_root->pdf->document()->pageCount() : 0;
    return m_sequence ? m_sequence->count() : 0;
}

void PreviewWindow::show(const std::vector<std::string>& paths)
{
    // Only the welcome page's size is kept.
    m_window->setRestoresSize({});
    std::error_code error;
    const bool single = paths.size() == 1;
    const bool folder = single && ImageSequence::isImage(paths.front())
            && std::filesystem::is_regular_file(paths.front(), error);
    m_sequenceConnections.clear();
    m_sequence = folder ? ImageSequence::folderOf(paths.front()) : ImageSequence::files(paths);
    m_sequenceConnections.push_back(m_sequence->changed.connect([this] { sequenceChanged(); }));
    m_sequenceConnections.push_back(m_sequence->currentWritten.connect([this] { currentWritten(); }));

    if (single && DocConverter::isPdfOrDocument(paths.front()))
        m_kind = DocumentKind::Pdf;
    else if (single && VideoPage::isVideoFile(paths.front()))
        m_kind = DocumentKind::Video;
    else if (single && !ImageSequence::isImage(paths.front()) && Syntax::isCodeOrTextFile(paths.front()))
        m_kind = DocumentKind::Code;
    else
        m_kind = DocumentKind::Image;

    m_opened = std::set<std::string>(paths.begin(), paths.end());
    m_mapPending = !m_mapped;
    if (m_kind == DocumentKind::Pdf) {
        // Until the document says how many pages it has.
        m_sidebarShown = false;
        updateSidebarReveal(false);
        m_root->image->clear();
        m_root->code->clear();
        m_root->video->clear();
        m_root->sidebar->setItems({});
        m_root->pdf->load(m_sequence->currentPath());
    } else if (m_kind == DocumentKind::Video) {
        m_sidebarShown = false;
        updateSidebarReveal(false);
        m_root->image->clear();
        m_root->pdf->clear();
        m_root->code->clear();
        m_root->sidebar->setItems({});
        m_root->video->load(m_sequence->currentPath());
    } else if (m_kind == DocumentKind::Code) {
        m_sidebarShown = false;
        updateSidebarReveal(false);
        m_root->image->clear();
        m_root->pdf->clear();
        m_root->video->clear();
        m_root->sidebar->setItems({});
        m_root->code->load(m_sequence->currentPath());
    } else {
        m_sidebarShown = m_application.settings().sidebarShown(kind());
        updateSidebarReveal(false);
        m_root->pdf->clear();
        m_root->code->clear();
        m_root->video->clear();
        m_root->sidebar->setItems(m_sequence->paths());
        m_root->image->load(m_sequence->currentPath());
    }
    m_root->gallery->setCurrentPath(m_sequence->currentPath());
    updateBackground();
    m_root->requestLayout();
    updateHeader();
    updateTitle();
}

void PreviewWindow::raise(const std::string& activationToken)
{
    if (m_mapPending) {
        m_activationToken = activationToken;
        return;
    }
    if (!m_mapped && isWelcome()) {
        m_window->resize(kWelcomeSize);
        m_window->setRestoresSize("Welcome");
    }
    m_window->show();
    m_mapped = true;
    m_window->activate(activationToken);
}

void PreviewWindow::sequenceChanged()
{
    if (m_sequence->isEmpty()) {
        // Not from inside the sequence's own signal.
        base::EventLoop::current()->post([this, alive = std::weak_ptr<bool>(m_alive)] {
            if (alive.expired() || !m_sequence || !m_sequence->isEmpty())
                return;
            m_sequenceConnections.clear();
            m_sequence.reset();
            // The next file sizes the window again, as the first one did.
            m_sized = false;
            m_kind = DocumentKind::Image;
            m_root->image->clear();
            m_root->pdf->clear();
            m_root->code->clear();
            m_root->video->clear();
            m_root->sidebar->setItems({});
            m_galleryOpen = false;
            m_galleryReveal = 0;
            m_root->gallery->setCurrentPath({});
            updateBackground();
            m_root->requestLayout();
            updateHeader();
            updateTitle();
        });
        return;
    }
    if (m_kind == DocumentKind::Pdf)
        return;
    if (m_kind == DocumentKind::Video) {
        m_root->video->load(m_sequence->currentPath());
        updateHeader();
        return;
    }
    if (m_kind == DocumentKind::Code) {
        m_root->code->load(m_sequence->currentPath());
        updateHeader();
        return;
    }
    m_root->sidebar->setItems(m_sequence->paths());
    if (m_sequence->currentPath() != m_root->image->shown().path)
        m_root->image->load(m_sequence->currentPath());
    else
        preloadNeighbours();
    m_root->gallery->setCurrentPath(m_sequence->currentPath());
    updateHeader();
}

void PreviewWindow::map()
{
    if (!m_mapPending)
        return;
    m_mapPending = false;
    m_window->show();
    m_mapped = true;
    m_window->activate(std::exchange(m_activationToken, std::string()));
}

void PreviewWindow::shown()
{
    if (!m_sized) {
        m_sized = true;
        if (!isFullScreen() && !m_window->states().maximized)
            m_window->resize(windowSizeFor(m_root->image->shown().info));
    }
    map();
    const std::string& path = m_root->image->shown().path;
    // A file still being turned shows the turns not written yet.
    if (const int unwritten = m_application.turnSaver().unwrittenTurns(path))
        m_root->image->viewer()->setQuarterTurns(unwritten);
    if (m_root->image->showsImage() && m_opened.erase(path)) {
        m_application.settings().addRecentFile(path);
        m_application.settings().addGalleryFiles({path});
    }
    m_root->gallery->setCurrentPath(path);
    preloadNeighbours();
    updateHeader();
    updateTitle();
}

void PreviewWindow::pdfStateChanged()
{
    PdfPage* page = m_root->pdf;
    if (page->hasFailed()) {
        map();
        m_root->requestLayout();
        m_root->requestPaint();
        updateHeader();
        updateTitle();
        return;
    }
    PdfDocument* document = page->document();
    if (!document || document->state() == PdfDocument::State::Opening)
        return;
    const bool ready = document->state() == PdfDocument::State::Ready;
    if (ready) {
        m_root->sidebar->setDocument(document);
        m_sidebarShown = m_application.settings().sidebarShown(DocumentKind::Pdf, document->pageCount() > 1);
        updateSidebarReveal(false);
        if (!m_sized) {
            m_sized = true;
            if (!isFullScreen() && !m_window->states().maximized)
                m_window->resize(windowSizeForPage(document->pageSizes().front()));
        }
        const std::string& origPath = page->path();
        if (m_opened.erase(origPath)) {
            m_application.settings().addRecentFile(origPath);
            m_application.settings().addGalleryFiles({origPath});
        }
        m_root->gallery->setCurrentPath(origPath);
    }
    map();
    // The dialog goes over the window, mapped first.
    if (document->state() == PdfDocument::State::Locked && !page->asksPassword())
        page->askPassword();
    m_root->requestLayout();
    m_root->requestPaint();
    updateHeader();
    updateTitle();
}

void PreviewWindow::codeStateChanged()
{
    CodePage* page = m_root->code;
    if (page->isReady()) {
        if (!m_sized) {
            m_sized = true;
            if (!isFullScreen() && !m_window->states().maximized)
                m_window->resize(windowSizeForCode());
        }
        const std::string& path = page->path();
        if (m_opened.erase(path)) {
            m_application.settings().addRecentFile(path);
            m_application.settings().addGalleryFiles({path});
        }
        m_root->gallery->setCurrentPath(path);
    }
    map();
    m_root->requestLayout();
    m_root->requestPaint();
    updateHeader();
    updateTitle();
}

void PreviewWindow::videoStateChanged()
{
    VideoPage* page = m_root->video;
    if (page->isReady()) {
        if (!m_sized) {
            m_sized = true;
            if (!isFullScreen() && !m_window->states().maximized)
                m_window->resize(windowSizeForVideo());
        }
        const std::string& path = page->path();
        if (m_opened.erase(path)) {
            m_application.settings().addRecentFile(path);
            m_application.settings().addGalleryFiles({path});
        }
        m_root->gallery->setCurrentPath(path);
    }
    updateBackground();
    map();
    m_root->requestLayout();
    m_root->requestPaint();
    updateHeader();
    updateTitle();
}

void PreviewWindow::preloadNeighbours()
{
    if (m_kind != DocumentKind::Image)
        return;
    const int index = currentIndex();
    std::vector<std::string> ahead;
    for (const int neighbour : {index + 1, index - 1}) {
        if (neighbour >= 0 && neighbour < count())
            ahead.push_back(m_sequence->paths()[size_t(neighbour)]);
    }
    m_root->image->preload(ahead);
}

void PreviewWindow::updateHeader()
{
    HeaderRow* row = m_root->row;
    const bool document = !isWelcome();
    const bool multiple = count() > 1;
    const bool pdf = document && m_kind == DocumentKind::Pdf;
    const bool code = document && m_kind == DocumentKind::Code;
    const bool video = document && m_kind == DocumentKind::Video;
    const bool zoomable = pdf ? m_root->pdf->isReady()
            : code            ? m_root->code->isReady()
            : video           ? m_root->video->isReady()
                              : document && m_root->image->showsImage();
    row->sidebar->setVisible(document && !code && !video);
    // A PDF goes through its pages in other ways; its arrows would step pages.
    row->previous->setVisible(multiple && !pdf && !code && !video);
    row->next->setVisible(multiple && !pdf && !code && !video);
    row->position->setVisible(multiple && !pdf && !code && !video);
    const int index = currentIndex();
    row->previous->setEnabled(index > 0);
    row->next->setEnabled(index + 1 < count());
    // TRANSLATORS: the shown image's place among the window's images, such as "3 of 24".
    row->position->setText(format(tr("{index} of {count}"),
                                  {{"index", std::to_string(index + 1)}, {"count", std::to_string(count())}}));
    row->showsPage = pdf && m_root->pdf->isReady();
    // TRANSLATORS: after a PDF's name on the header's line: the page most in sight and the number of pages.
    row->page->setText(format(tr("Page {page} of {count}"),
                              {{"page", std::to_string(index + 1)}, {"count", std::to_string(count())}}));
    row->title->setVisible(document);
    row->title->setText(shownName());
    row->wantsZoom = document;
    row->zoomOut->setEnabled(zoomable);
    row->zoomIn->setEnabled(zoomable);
    row->wantsRotate = document && !pdf && !code && !video;
    row->rotate->setEnabled(canRotate());
    row->wantsSearch = pdf || code;
    row->search->setEnabled((pdf && m_root->pdf->isReady()) || (code && m_root->code->isReady()));

    row->gallery->setVisible(document);
    row->gallery->setChecked(document && m_galleryOpen);
    row->pin->setVisible(true);
    row->pin->setChecked(m_floating);
    row->pin->setGlyphColor(m_floating ? std::optional<ui::Color>(ui::Theme::current().highlight) : std::nullopt);
    row->opacity->setVisible(true);
    row->opacity->setChecked(m_floatingPanel && m_floatingPanel->isOpen());
    row->opacity->setGlyphColor(m_windowOpacity < 0.99
                                        ? std::optional<ui::Color>(ui::Theme::current().highlight)
                                        : std::nullopt);

    if (m_root->sidebar->current() != index)
        m_root->sidebar->setCurrent(index);
    row->updateGroups();
    row->requestLayout();
}

std::string PreviewWindow::shownName() const
{
    if (m_kind == DocumentKind::Pdf)
        return std::filesystem::path(m_root->pdf->path()).filename().string();
    if (m_kind == DocumentKind::Code)
        return std::filesystem::path(m_root->code->path()).filename().string();
    if (m_kind == DocumentKind::Video)
        return std::filesystem::path(m_root->video->path()).filename().string();
    return m_root->image->shown().name;
}

void PreviewWindow::updateTitle()
{
    const std::string name = shownName();
    m_window->setTitle(isWelcome() || name.empty() ? std::string(tr("Miyoru Preview")) : name);
}

void PreviewWindow::updateBackground()
{
    if (!isWelcome() && m_kind == DocumentKind::Video && videoUsesSurface()) {
        m_window->setBackgroundColor(ui::Color {0, 0, 0, 0});
    } else {
        m_window->setBackgroundColor(m_window->isActive() ? ui::ColorId::TranslucentWindowBackground
                                                          : ui::ColorId::TranslucentWindowBackgroundInactive);
    }
    // Views colour their text by it as they lay out.
    m_window->requestLayout();
}

void PreviewWindow::updateGalleryItems()
{
    const std::vector<std::string> items = m_application.settings().galleryFiles();
    m_root->gallery->setItems(items);
    m_root->galleryHandle->setItemCount(items.size());
}

void PreviewWindow::toggleGallery()
{
    if (isWelcome())
        return;
    setGalleryOpen(!m_galleryOpen, true);
}

void PreviewWindow::setGalleryOpen(bool open, bool animate)
{
    if (isWelcome() && open)
        return;
    m_galleryOpen = open;
    updateGalleryReveal(animate);
    updateHeader();
}

void PreviewWindow::updateGalleryReveal(bool animate)
{
    const double target = m_galleryOpen ? 1.0 : 0.0;
    if (!animate || ui::Application::instance()->platform() == ui::Application::Platform::Headless) {
        m_galleryAnimation->stop();
        m_galleryTo = target;
        m_galleryReveal = target;
    } else if (target != m_galleryTo || !m_galleryAnimation->isRunning()) {
        m_galleryFrom = m_galleryReveal;
        m_galleryTo = target;
        if (m_galleryFrom != m_galleryTo)
            m_galleryAnimation->start();
    }
    m_root->requestLayout();
    m_root->requestPaint();
}

void PreviewWindow::dragGalleryBy(double deltaPx)
{
    m_galleryAnimation->stop();
    const double sheetH = std::max(120.0, m_root->gallery->sheetHeight());
    m_galleryReveal = std::clamp(m_galleryReveal + deltaPx / sheetH, 0.0, 1.0);
    m_galleryFrom = m_galleryTo = m_galleryReveal;
    m_root->requestLayout();
    m_root->requestPaint();
}

void PreviewWindow::finishGalleryDrag()
{
    const bool open = m_galleryOpen ? (m_galleryReveal > 0.72) : (m_galleryReveal > 0.22);
    setGalleryOpen(open, true);
}

void PreviewWindow::openFromGallery(const std::string& path)
{
    if (path.empty())
        return;
    // Keep the current floating window size steady when switching items from gallery.
    if (!isWelcome())
        m_sized = true;
    show({path});
    setGalleryOpen(false, true);
}

void PreviewWindow::openGalleryAddDialog()
{
    m_chooser = std::make_unique<ui::FileChooser>(m_window.get());
    m_chooser->setMode(ui::FileChooser::Mode::OpenFiles);
    m_chooser->setTitle(tr("Add Files to Gallery"));
    addSupportedFilters(m_chooser.get());
    if (!isWelcome())
        m_chooser->setCurrentFolder(std::filesystem::path(currentPath()).parent_path().string());
    m_chooser->onAccepted = [this](const std::vector<std::string>& paths, const std::string&) {
        m_application.settings().addGalleryFiles(paths);
        if (isWelcome() && !paths.empty())
            openFromGallery(paths.front());
    };
    m_chooser->open();
}

void PreviewWindow::setFloating(bool floating)
{
    if (m_floating == floating)
        return;
    m_floating = floating;
    m_window->setAlwaysOnTop(floating);
    m_application.settings().setFloating(floating);
    if (m_floatingPanel)
        m_floatingPanel->setValues(m_floating, m_windowOpacity);
    updateHeader();
    m_root->requestLayout();
}

void PreviewWindow::toggleFloating()
{
    setFloating(!m_floating);
}

void PreviewWindow::setWindowOpacity(double opacity)
{
    opacity = std::clamp(opacity, PreviewSettings::kMinOpacity, PreviewSettings::kMaxOpacity);
    if (std::abs(opacity - m_windowOpacity) < 0.005)
        return;
    m_windowOpacity = opacity;
    m_window->setOpacity(opacity);
    m_application.settings().setWindowOpacity(opacity);
    if (m_floatingPanel)
        m_floatingPanel->setValues(m_floating, m_windowOpacity);
    updateHeader();
}

void PreviewWindow::stepOpacity(double delta)
{
    setWindowOpacity(m_windowOpacity + delta);
}

void PreviewWindow::toggleFloatingPanel()
{
    if (!m_floatingPanel) {
        m_floatingPanel = std::make_unique<FloatingPanel>(m_window.get(), m_root->row->opacity);
        m_floatingPanel->onFloatingChanged = [this](bool f) { setFloating(f); };
        m_floatingPanel->onOpacityChanged = [this](double op) { setWindowOpacity(op); };
        m_floatingPanel->onResizePreset = [this](ui::SizeF size) { resizeWindowTo(size); };
        m_floatingPanel->onResizeStep = [this](double factor) { resizeWindowBy(factor); };
        m_floatingPanel->onClosed = [this] { updateHeader(); };
    }
    m_floatingPanel->show(m_floating, m_windowOpacity);
    updateHeader();
}

void PreviewWindow::resizeWindowBy(double factor)
{
    const ui::SizeF cur = m_window->size();
    resizeWindowTo({cur.width * factor, cur.height * factor});
}

void PreviewWindow::resizeWindowTo(ui::SizeF size)
{
    ui::SizeF avail = m_window->availableSize();
    if (avail.width <= 0 || avail.height <= 0)
        avail = {1280, 800};
    const double w = std::clamp(std::round(size.width), kInteractiveMinimumWidth, avail.width);
    const double h = std::clamp(std::round(size.height), kInteractiveMinimumHeight, avail.height);
    m_sized = true;
    m_window->resize({w, h});
}

ui::SizeF PreviewWindow::windowSizeFor(const ui::ImageInfo& info) const
{
    ui::SizeF area = m_window->availableSize();
    if (area.width <= 0 || area.height <= 0)
        area = {1280, 800};
    const double sidebar = m_sidebarShown ? m_sidebarWidth : 0;
    ui::SizeF content {kMinimumContentWidth, kMinimumContentHeight};
    if (info.readable && info.width > 0 && info.height > 0) {
        // One image pixel to a device pixel, shrunk into a large share of the work area.
        const double ratio = m_window->scale() > 0 ? m_window->scale() : 1;
        const double width = info.width / ratio;
        const double height = info.height / ratio;
        const double scale = std::min({1.0, (std::floor(area.width * 0.75) - sidebar) / width,
                                       (std::floor(area.height * 0.8) - kHeaderHeight) / height});
        content = {std::max(kMinimumContentWidth, std::round(width * scale)),
                   std::max(kMinimumContentHeight, std::round(height * scale))};
    } else if (info.readable) {
        // Without a size in its header the image fits this.
        content = {720, 540};
    }
    return {content.width + sidebar, content.height + kHeaderHeight};
}

// The first page at 100% beside the sidebar, at most 85% of the work area's
// height, and within its width.
ui::SizeF PreviewWindow::windowSizeForPage(ui::SizeF page) const
{
    ui::SizeF area = m_window->availableSize();
    if (area.width <= 0 || area.height <= 0)
        area = {1280, 800};
    const double sidebar = m_sidebarShown ? m_sidebarWidth : 0;
    const double width = std::min(page.width + 2 * PdfView::kMargin, std::floor(area.width * 0.9) - sidebar);
    const double height = std::min(page.height + 2 * PdfView::kMargin, std::floor(area.height * 0.85) - kHeaderHeight);
    return {std::max(kMinimumContentWidth, std::round(width)) + sidebar,
            std::max(kMinimumContentHeight, std::round(height)) + kHeaderHeight};
}

ui::SizeF PreviewWindow::windowSizeForCode() const
{
    ui::SizeF area = m_window->availableSize();
    if (area.width <= 0 || area.height <= 0)
        area = {1280, 800};
    return {std::min(820.0, std::floor(area.width * 0.75)),
            std::min(620.0, std::floor(area.height * 0.8))};
}

ui::SizeF PreviewWindow::windowSizeForVideo() const
{
    ui::SizeF area = m_window->availableSize();
    if (area.width <= 0 || area.height <= 0)
        area = {1280, 800};
    const Player::Size ps = m_root->video->player().videoSize();
    if (ps.isEmpty())
        return {std::min(760.0, std::floor(area.width * 0.75)),
                std::min(480.0, std::floor(area.height * 0.8))};
    const double scale = std::min({1.0, std::floor(area.width * 0.75) / double(ps.width),
                                   (std::floor(area.height * 0.8) - kHeaderHeight) / double(ps.height)});
    return {std::max(kMinimumContentWidth, std::round(ps.width * scale)),
            std::max(kMinimumContentHeight, std::round(ps.height * scale)) + kHeaderHeight};
}

ui::SizeF PreviewWindow::viewportFor(const ui::ImageInfo& info) const
{
    if (m_sized || isFullScreen() || m_window->states().maximized)
        return m_root->image->viewport();
    const ui::SizeF size = windowSizeFor(info);
    return {size.width - (m_sidebarShown ? m_sidebarWidth : 0), size.height - kHeaderHeight};
}

void PreviewWindow::step(int delta)
{
    if (m_kind == DocumentKind::Video && m_sequence) {
        m_root->video->seekBy(delta * 5.0);
        return;
    }
    if (m_sequence)
        goTo(currentIndex() + delta);
}

void PreviewWindow::goTo(int index)
{
    if (!m_sequence)
        return;
    if (m_kind == DocumentKind::Pdf)
        m_root->pdf->view()->goToPage(index);
    else
        m_sequence->setCurrentIndex(index);
}

void PreviewWindow::pageStep(int delta)
{
    if (m_kind == DocumentKind::Video && m_sequence) {
        m_root->video->togglePlayPause();
        return;
    }
    if (m_kind == DocumentKind::Pdf && m_sequence)
        m_root->pdf->view()->scrollScreen(delta);
    else if (m_kind == DocumentKind::Code && m_sequence) {
        CodeView* v = m_root->code->view();
        const ui::PointF pos = v->scrollPosition();
        v->setScrollPosition({pos.x, pos.y + delta * std::max(40.0, v->geometry().height - kHeaderHeight - 40.0)});
    } else
        step(delta);
}

void PreviewWindow::zoomIn()
{
    PdfView* pages = m_root->pdf->view();
    ImageViewer* viewer = m_root->image->viewer();
    CodeView* code = m_root->code->view();
    if (m_kind == DocumentKind::Pdf && m_root->pdf->isReady())
        pages->zoomBy(kZoomStep, pages->center(), true);
    else if (m_kind == DocumentKind::Code && m_root->code->isReady())
        code->zoomBy(1.25, code->center(), true);
    else if (m_kind == DocumentKind::Video && m_root->video->isReady())
        m_root->video->zoomBy(1.35, m_root->video->center());
    else if (m_kind == DocumentKind::Image && m_root->image->showsImage())
        viewer->zoomBy(kZoomStep, viewer->center(), true);
}

void PreviewWindow::zoomOut()
{
    PdfView* pages = m_root->pdf->view();
    ImageViewer* viewer = m_root->image->viewer();
    CodeView* code = m_root->code->view();
    if (m_kind == DocumentKind::Pdf && m_root->pdf->isReady())
        pages->zoomBy(1 / kZoomStep, pages->center(), true);
    else if (m_kind == DocumentKind::Code && m_root->code->isReady())
        code->zoomBy(1.0 / 1.25, code->center(), true);
    else if (m_kind == DocumentKind::Video && m_root->video->isReady())
        m_root->video->zoomBy(1.0 / 1.35, m_root->video->center());
    else if (m_kind == DocumentKind::Image && m_root->image->showsImage())
        viewer->zoomBy(1 / kZoomStep, viewer->center(), true);
}

void PreviewWindow::zoomToFit()
{
    if (m_kind == DocumentKind::Pdf && m_root->pdf->isReady())
        m_root->pdf->view()->zoomToFit();
    else if (m_kind == DocumentKind::Code && m_root->code->isReady())
        m_root->code->view()->zoomToFit();
    else if (m_kind == DocumentKind::Video && m_root->video->isReady())
        m_root->video->zoomToFit();
    else if (m_kind == DocumentKind::Image && m_root->image->showsImage())
        m_root->image->viewer()->zoomToFit();
}

void PreviewWindow::zoomToActualSize()
{
    if (m_kind == DocumentKind::Pdf && m_root->pdf->isReady())
        m_root->pdf->view()->zoomToActualSize();
    else if (m_kind == DocumentKind::Code && m_root->code->isReady())
        m_root->code->view()->zoomToActualSize();
    else if (m_kind == DocumentKind::Video && m_root->video->isReady())
        m_root->video->zoomToFit();
    else if (m_kind == DocumentKind::Image && m_root->image->showsImage())
        m_root->image->viewer()->zoomToActualSize();
}

void PreviewWindow::toggleSidebar()
{
    if (isWelcome() || m_kind == DocumentKind::Code || m_kind == DocumentKind::Video)
        return;
    m_sidebarShown = !m_sidebarShown;
    m_application.settings().setSidebarShown(kind(), m_sidebarShown);
    updateSidebarReveal(true);
    updateHeader();
}

void PreviewWindow::updateSidebarReveal(bool animate)
{
    const double reveal = m_sidebarShown ? 1 : 0;
    if (!animate || ui::Application::instance()->platform() == ui::Application::Platform::Headless) {
        m_revealAnimation->stop();
        m_revealTo = reveal;
        m_sidebarReveal = reveal;
    } else if (reveal != m_revealTo || !m_revealAnimation->isRunning()) {
        m_revealFrom = m_sidebarReveal;
        m_revealTo = reveal;
        if (m_revealFrom != m_revealTo)
            m_revealAnimation->start();
    }
    m_root->requestLayout();
    m_root->requestPaint();
}

bool PreviewWindow::isFullScreen() const
{
    return m_window->states().fullScreen;
}

void PreviewWindow::toggleFullScreen()
{
    if (!isWelcome() || isFullScreen())
        m_window->setFullScreen(!isFullScreen());
}

// Image as PNG for any program to paste, as the file's own type besides, and
// the file; read and encoded on a worker.
void PreviewWindow::copy()
{
    if (m_kind == DocumentKind::Pdf) {
        m_root->pdf->view()->copy();
        return;
    }
    if (m_kind == DocumentKind::Code) {
        m_root->code->view()->copy();
        return;
    }
    if (!m_root->image->showsImage())
        return;
    const ShownFile& file = m_root->image->shown();
    struct Copied
    {
        std::string png;
        std::string own;
    };
    m_copy = base::ThreadPool::global().run(
            [path = file.path, type = file.mimeType] {
                Copied copied;
                copied.own = base::file::read(path).value_or(std::string());
                if (type == "image/png")
                    copied.png = std::exchange(copied.own, std::string());
                else
                    copied.png = ui::Image::fromFile(path).encodePng();
                return copied;
            },
            [path = file.path, type = file.mimeType](Copied copied) {
                ui::MimeData data;
                if (!copied.png.empty())
                    data.setData("image/png", std::move(copied.png));
                if (!copied.own.empty())
                    data.setData(type, std::move(copied.own));
                data.setUrls({base::url::fromLocalFile(path)});
                ui::Clipboard::setMimeData(data);
            });
}

void PreviewWindow::selectAll()
{
    if (m_kind == DocumentKind::Pdf && m_root->pdf->isReady())
        m_root->pdf->view()->selectAll();
    else if (m_kind == DocumentKind::Code && m_root->code->isReady())
        m_root->code->view()->selectAll();
}

void PreviewWindow::showFind()
{
    if (m_kind == DocumentKind::Pdf)
        m_root->pdf->showFind();
    else if (m_kind == DocumentKind::Code)
        m_root->code->showFind();
}

void PreviewWindow::findNext(bool backwards)
{
    if (m_kind == DocumentKind::Pdf)
        m_root->pdf->findNext(backwards);
    else if (m_kind == DocumentKind::Code)
        m_root->code->findNext(backwards);
}

void PreviewWindow::showGoToPage()
{
    if (m_kind == DocumentKind::Pdf)
        m_root->pdf->showGoToPage();
}

void PreviewWindow::setShowsContents(bool contents)
{
    if (m_kind != DocumentKind::Pdf)
        return;
    if (!m_sidebarShown)
        toggleSidebar();
    m_root->sidebar->setShowsContents(contents);
}

bool PreviewWindow::canRotate() const
{
    const ShownFile& file = m_root->image->shown();
    return !isWelcome() && m_kind == DocumentKind::Image && m_root->image->showsImage() && !file.info.animated
            && rotation::canTurn(file.path, file.mimeType);
}

// The picture turns at once; the file follows on the process's save thread.
void PreviewWindow::rotate(int delta)
{
    if (!canRotate())
        return;
    const ShownFile& file = m_root->image->shown();
    ImageViewer* viewer = m_root->image->viewer();
    viewer->setQuarterTurns(viewer->quarterTurns() + delta);
    m_application.turnSaver().turn(file.path, file.mimeType, delta);
}

void PreviewWindow::turnWritten(const std::string& path, int error)
{
    if (!m_sequence)
        return;
    const std::vector<std::string>& paths = m_sequence->paths();
    if (std::find(paths.begin(), paths.end(), path) == paths.end())
        return;
    if (error) {
        if (!m_toast)
            m_toast = std::make_unique<ui::Toast>(m_window.get());
        const std::string name = std::filesystem::path(path).filename().string();
        if (error == rotation::kUnreadable) {
            m_toast->show(format(tr("Could not rotate {name}: it cannot be read as a JPEG or PNG image"),
                                 {{"name", name}}));
        } else {
            // TRANSLATORS: {reason} is the system's error text, such as "Permission denied".
            m_toast->show(format(tr("Could not rotate {name}: {reason}"),
                                 {{"name", name}, {"reason", std::strerror(error)}}));
        }
    }
    m_root->sidebar->refresh();
    // Decoded again as the file now is, which looks as it did turned; the
    // zoom and the place stay. Not while another file is on its way in.
    if (m_root->image->shown().path == path && currentPath() == path)
        m_root->image->reload(path);
}

void PreviewWindow::currentWritten()
{
    const std::string path = m_sequence->currentPath();
    if (m_kind == DocumentKind::Pdf) {
        m_root->pdf->load(path);
        return;
    }
    if (m_kind == DocumentKind::Code) {
        m_root->code->load(path);
        return;
    }
    const TurnSaver& saver = m_application.turnSaver();
    // Our own writes: each brings its reload.
    if (saver.unwrittenTurns(path) != 0 || saver.writtenStamp(path) == TurnSaver::fileStamp(path))
        return;
    m_root->image->load(path);
}

void PreviewWindow::showInFiles()
{
    if (!isWelcome())
        m_application.showInFiles(currentPath());
}

void PreviewWindow::moveToTrash()
{
    const std::string path = (m_kind == DocumentKind::Pdf || m_kind == DocumentKind::Code
                              || m_kind == DocumentKind::Video)
            ? currentPath()
            : m_root->image->shown().path;
    if (isWelcome() || path.empty())
        return;
    files::Task* task = files::trash({files::Url::fromLocalFile(path)});
    task->whenFinished([this, path, alive = std::weak_ptr<bool>(m_alive)](files::Task* finished) {
        if (!alive.expired() && m_sequence && finished->state() == files::Task::State::Succeeded)
            m_sequence->remove(path);
    });
}

void PreviewWindow::openDialog()
{
    m_chooser = std::make_unique<ui::FileChooser>(m_window.get());
    m_chooser->setMode(ui::FileChooser::Mode::OpenFiles);
    m_chooser->setTitle(tr("Open"));
    addSupportedFilters(m_chooser.get());
    if (!isWelcome())
        m_chooser->setCurrentFolder(std::filesystem::path(currentPath()).parent_path().string());
    m_chooser->onAccepted = [this](const std::vector<std::string>& paths, const std::string&) {
        m_application.settings().addGalleryFiles(paths);
        m_application.open(paths);
    };
    m_chooser->open();
}

void PreviewWindow::close()
{
    if (m_floatingPanel)
        m_floatingPanel->close();
    m_application.releaseWindow(this);
}

void PreviewWindow::openContextMenu(ui::PointF position)
{
    m_contextMenu = std::make_unique<ui::Menu>();
    m_contextMenu->addItem(tr("Copy"), [this] { copy(); });
    m_contextMenu->addSeparator();
    m_contextMenu->addItem(tr("Show in Files"), [this] { showInFiles(); });
    m_contextMenu->addItem(tr("Move to Trash"), [this] { moveToTrash(); });
    m_contextMenu->popup(m_window.get(), position);
}

void PreviewWindow::openPdfContextMenu(ui::PointF position, const std::string& uri)
{
    m_contextMenu = std::make_unique<ui::Menu>();
    if (!uri.empty()) {
        m_contextMenu->addItem(tr("Copy Link"), [uri] { ui::Clipboard::setText(uri); });
        m_contextMenu->addSeparator();
    }
    const size_t copyRow = m_contextMenu->addItem(tr("Copy"), [this] { copy(); });
    m_contextMenu->setItemEnabled(copyRow, m_root->pdf->view()->hasSelection());
    m_contextMenu->addItem(tr("Select All"), [this] { selectAll(); });
    m_contextMenu->popup(m_window.get(), position);
}

void PreviewWindow::openCodeContextMenu(ui::PointF position)
{
    m_contextMenu = std::make_unique<ui::Menu>();
    m_contextMenu->addItem(m_root->code->view()->hasSelection() ? tr("Copy") : tr("Copy All"), [this] { copy(); });
    m_contextMenu->addItem(tr("Select All"), [this] { selectAll(); });
    m_contextMenu->addSeparator();
    m_contextMenu->addItem(tr("Find…"), [this] { showFind(); });
    m_contextMenu->addSeparator();
    m_contextMenu->addItem(tr("Show in Files"), [this] { showInFiles(); });
    m_contextMenu->popup(m_window.get(), position);
}

void PreviewWindow::openVideoContextMenu(ui::PointF position)
{
    m_contextMenu = std::make_unique<ui::Menu>();
    m_contextMenu->addItem(m_root->video->player().paused() ? tr("Play") : tr("Pause"),
                           [this] { m_root->video->togglePlayPause(); });
    m_contextMenu->addItem(m_root->video->player().muted() ? tr("Unmute") : tr("Mute"),
                           [this] { m_root->video->toggleMute(); });
    m_contextMenu->addItem(tr("Reset Video Zoom"), [this] { m_root->video->zoomToFit(); });
    m_contextMenu->addSeparator();
    m_contextMenu->addItem(tr("Show in Files"), [this] { showInFiles(); });
    m_contextMenu->popup(m_window.get(), position);
}

void PreviewWindow::showAbout()
{
    if (!m_about) {
        m_about = std::make_unique<ui::AboutDialog>(m_window.get());
        m_about->setName(tr("Miyoru Preview"));
        m_about->setDescription(tr("View images, code, PDF, DOC, PPT, and videos"));
        m_about->setIconSource("miyoru-preview");
        m_about->onLinkActivated = [this](const std::string& link) {
            m_application.openUri(link, m_about->window() ? m_about->window() : m_window.get());
        };
    }
    m_about->show();
}

void PreviewWindow::showShortcuts()
{
    if (!m_shortcuts)
        m_shortcuts = std::make_unique<ShortcutsDialog>(m_window.get());
    m_shortcuts->show();
}

void PreviewWindow::poke()
{
    m_pointerActive = true;
    m_idle.start();
    updateChrome();
}

void PreviewWindow::updateChrome()
{
    const double target = !isFullScreen() || isWelcome() || m_pointerActive ? 1 : 0;
    if (target == m_chromeTo)
        return;
    HeaderBar* bar = m_root->bar;
    const auto apply = [this, bar](double opacity) {
        m_chromeOpacity = opacity;
        bar->setOpacity(opacity);
        bar->setVisible(opacity > 0);
        m_root->requestLayout();
    };
    m_chromeFrom = m_chromeOpacity;
    m_chromeTo = target;
    if (!m_chrome) {
        m_chrome = std::make_unique<ui::Animation>(m_window.get());
        m_chrome->setDuration(200ms);
        m_chrome->onUpdate = [this, apply](double value) { apply(m_chromeFrom + (m_chromeTo - m_chromeFrom) * value); };
    }
    m_chrome->stop();
    if (ui::Application::instance()->platform() == ui::Application::Platform::Headless)
        apply(target);
    else
        m_chrome->start();
}

void PreviewWindow::retranslate()
{
    if (m_contextMenu && m_contextMenu->isOpen())
        m_contextMenu->close();
    buildMainMenu();
    m_root->welcome->retranslate();
    m_root->image->retranslate();
    m_root->pdf->retranslate();
    m_root->code->retranslate();
    m_root->video->retranslate();
    m_root->gallery->retranslate();
    m_root->galleryHandle->retranslate();
    updateHeader();
    updateTitle();
}
