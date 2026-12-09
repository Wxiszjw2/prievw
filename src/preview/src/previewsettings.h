// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "base/signal.h"

#include <string>
#include <vector>

// What a window shows; the sidebar is kept per kind.
enum class DocumentKind {
    Image,
    Pdf,
    Code,
    Video,
};

// preview.conf: sidebar state, recent files, gallery items, floating mode,
// and window transparency.
class PreviewSettings
{
public:
    static constexpr size_t kRecentCapacity = 20;
    static constexpr size_t kGalleryCapacity = 60;
    static constexpr double kMinOpacity = 0.25;
    static constexpr double kMaxOpacity = 1.0;

    explicit PreviewSettings(std::string file);

    // ~/.config/cutefish/preview.conf.
    static std::string defaultPath();

    // `unset` until the sidebar is toggled for the kind.
    bool sidebarShown(DocumentKind kind, bool unset = false) const;
    void setSidebarShown(DocumentKind kind, bool shown);
    // One for every kind; `unset` until the sidebar is resized.
    double sidebarWidth(double unset) const;
    void setSidebarWidth(double width);

    // Local paths, newest first; files gone from disk are left out.
    std::vector<std::string> recentFiles() const;
    void addRecentFile(const std::string& path);
    void clearRecentFiles();

    // Gallery shelf files (mixed PDF, DOC, PPT, code, images).
    std::vector<std::string> galleryFiles() const;
    void addGalleryFiles(const std::vector<std::string>& paths);
    void removeGalleryFile(const std::string& path);
    void clearGalleryFiles();

    // Always-on-top floating mode and window opacity (0.25..1.0).
    bool floating(bool fallback = false) const;
    void setFloating(bool floating);
    double windowOpacity(double fallback = 1.0) const;
    void setWindowOpacity(double opacity);

    cutefish::base::Signal<> recentFilesChanged;
    cutefish::base::Signal<> galleryFilesChanged;

private:
    void writeRecentFiles();
    void writeGalleryFiles();

    std::string m_file;
    std::vector<std::string> m_recentFiles;
    std::vector<std::string> m_galleryFiles;
};
