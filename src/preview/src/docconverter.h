// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "ui/geometry.h"

#include <string>

// Converts office and rich document formats (.doc, .docx, .ppt, .pptx,
// .xlsx, .odt, .odp, .ods, .rtf) into cached PDF files so PdfPage can
// display them with full tile rendering, pinch-to-zoom, thumbnails, search,
// and text selection.
class DocConverter
{
public:
    struct Result
    {
        bool ok = false;
        std::string pdfPath;
        std::string error;
    };

    static bool isConvertibleDocument(const std::string& path);
    static bool isPdfOrDocument(const std::string& path);

    // Short uppercase badge for UI cards (e.g. "PDF", "DOCX", "PPTX").
    static std::string shortBadge(const std::string& path);
    static cutefish::ui::Color badgeColor(const std::string& path);

    // Converts `sourcePath` to a PDF stored under cache (or `cacheRoot` if
    // provided for tests). Safe to call on a worker thread.
    static Result convertToPdf(const std::string& sourcePath, const std::string& cacheRoot = {});

    // Exposed for direct unit testing of the built-in native C++ converter
    // (bypassing any system LibreOffice binary).
    static bool convertNativeToPdf(const std::string& sourcePath, const std::string& outputPdfPath);
};
