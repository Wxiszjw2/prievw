// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#include "previewsettings.h"

#include "base/paths.h"
#include "base/settings.h"

#include <algorithm>
#include <filesystem>

using namespace cutefish;

static constexpr const char* kRecentKey = "Recent/Files";
static constexpr const char* kGalleryKey = "Gallery/Files";
static constexpr const char* kSidebarWidthKey = "Sidebar/Width";
static constexpr const char* kFloatingKey = "Window/Floating";
static constexpr const char* kOpacityKey = "Window/Opacity";

static std::string sidebarKey(DocumentKind kind)
{
    switch (kind) {
    case DocumentKind::Image:
        return "Sidebar/Images";
    case DocumentKind::Pdf:
        return "Sidebar/Documents";
    case DocumentKind::Code:
        return "Sidebar/Code";
    case DocumentKind::Video:
        return "Sidebar/Videos";
    }
    return {};
}

static std::vector<std::string> existingFiles(const std::vector<std::string>& input)
{
    std::vector<std::string> files;
    std::error_code error;
    for (const std::string& path : input) {
        if (!path.empty() && std::filesystem::exists(path, error))
            files.push_back(path);
    }
    return files;
}

PreviewSettings::PreviewSettings(std::string file)
    : m_file(std::move(file))
{
    const base::Settings settings(m_file);
    m_recentFiles = settings.stringListValue(kRecentKey);
    if (m_recentFiles.size() > kRecentCapacity)
        m_recentFiles.resize(kRecentCapacity);
    m_galleryFiles = settings.stringListValue(kGalleryKey);
    if (m_galleryFiles.size() > kGalleryCapacity)
        m_galleryFiles.resize(kGalleryCapacity);
}

std::string PreviewSettings::defaultPath()
{
    return base::paths::cutefishConfig("preview");
}

bool PreviewSettings::sidebarShown(DocumentKind kind, bool unset) const
{
    return base::Settings(m_file).boolValue(sidebarKey(kind), unset);
}

void PreviewSettings::setSidebarShown(DocumentKind kind, bool shown)
{
    base::Settings settings(m_file);
    settings.setValue(sidebarKey(kind), shown);
    settings.sync();
}

double PreviewSettings::sidebarWidth(double unset) const
{
    return base::Settings(m_file).doubleValue(kSidebarWidthKey, unset);
}

void PreviewSettings::setSidebarWidth(double width)
{
    base::Settings settings(m_file);
    settings.setValue(kSidebarWidthKey, width);
    settings.sync();
}

std::vector<std::string> PreviewSettings::recentFiles() const
{
    return existingFiles(m_recentFiles);
}

void PreviewSettings::addRecentFile(const std::string& path)
{
    if (!m_recentFiles.empty() && m_recentFiles.front() == path)
        return;
    std::erase(m_recentFiles, path);
    m_recentFiles.insert(m_recentFiles.begin(), path);
    if (m_recentFiles.size() > kRecentCapacity)
        m_recentFiles.resize(kRecentCapacity);
    writeRecentFiles();
    recentFilesChanged.emit();
}

void PreviewSettings::clearRecentFiles()
{
    m_recentFiles.clear();
    writeRecentFiles();
    recentFilesChanged.emit();
}

void PreviewSettings::writeRecentFiles()
{
    base::Settings settings(m_file);
    if (m_recentFiles.empty())
        settings.remove(kRecentKey);
    else
        settings.setValue(kRecentKey, m_recentFiles);
    settings.sync();
}

std::vector<std::string> PreviewSettings::galleryFiles() const
{
    return existingFiles(m_galleryFiles);
}

void PreviewSettings::addGalleryFiles(const std::vector<std::string>& paths)
{
    bool changed = false;
    // Insert in reverse so the first item in `paths` ends up newest at front,
    // or append preserving order when adding new items.
    for (auto it = paths.rbegin(); it != paths.rend(); ++it) {
        if (it->empty())
            continue;
        std::error_code error;
        if (!std::filesystem::exists(*it, error))
            continue;
        if (std::find(m_galleryFiles.begin(), m_galleryFiles.end(), *it) != m_galleryFiles.end()) {
            // Keep existing order when already present.
            continue;
        }
        m_galleryFiles.insert(m_galleryFiles.begin(), *it);
        changed = true;
    }
    if (!changed)
        return;
    if (m_galleryFiles.size() > kGalleryCapacity)
        m_galleryFiles.resize(kGalleryCapacity);
    writeGalleryFiles();
    galleryFilesChanged.emit();
}

void PreviewSettings::removeGalleryFile(const std::string& path)
{
    const size_t before = m_galleryFiles.size();
    std::erase(m_galleryFiles, path);
    if (m_galleryFiles.size() == before)
        return;
    writeGalleryFiles();
    galleryFilesChanged.emit();
}

void PreviewSettings::clearGalleryFiles()
{
    if (m_galleryFiles.empty())
        return;
    m_galleryFiles.clear();
    writeGalleryFiles();
    galleryFilesChanged.emit();
}

void PreviewSettings::writeGalleryFiles()
{
    base::Settings settings(m_file);
    if (m_galleryFiles.empty())
        settings.remove(kGalleryKey);
    else
        settings.setValue(kGalleryKey, m_galleryFiles);
    settings.sync();
}

bool PreviewSettings::floating(bool fallback) const
{
    return base::Settings(m_file).boolValue(kFloatingKey, fallback);
}

void PreviewSettings::setFloating(bool floating)
{
    base::Settings settings(m_file);
    settings.setValue(kFloatingKey, floating);
    settings.sync();
}

double PreviewSettings::windowOpacity(double fallback) const
{
    const double val = base::Settings(m_file).doubleValue(kOpacityKey, fallback);
    return std::clamp(val, kMinOpacity, kMaxOpacity);
}

void PreviewSettings::setWindowOpacity(double opacity)
{
    base::Settings settings(m_file);
    settings.setValue(kOpacityKey, std::clamp(opacity, kMinOpacity, kMaxOpacity));
    settings.sync();
}
