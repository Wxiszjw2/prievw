// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "ui/geometry.h"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

enum class SyntaxStyle : uint8_t {
    Normal,
    Keyword,
    Type,
    Constant,
    String,
    Escape,
    Number,
    Comment,
    Preprocessor,
    Function,
    Variable,
    Heading,
    Emphasis,
    Strong,
    Code,
    Link,
    Tag,
    Attribute,
    Key,
    Section,
    Added,
    Removed,
    DiffHeader,
    Error,
    Warning,
};

struct SyntaxSpan
{
    int start = 0;
    int length = 0;
    SyntaxStyle style = SyntaxStyle::Normal;
};

struct SyntaxLanguage;

namespace Syntax {

using State = int;

const SyntaxLanguage* language(std::string_view id);
std::string id(const SyntaxLanguage* language);
std::string name(std::string_view id);

// Detects language id from filename, optional first line (shebang / XML prolog),
// and MIME type. Returns "text" for plain text or empty string if unknown.
std::string detect(const std::string& fileName, std::string_view firstLine = {});

// True when `path` is a known code/markup/config/text file (or a readable
// small text file without binary NUL bytes). Excludes images, PDFs, and
// convertible office documents.
bool isCodeOrTextFile(const std::string& path);

// Short display badge (e.g. "PY", "C++", "C#", "TXT") and accent color.
std::string shortBadge(const std::string& path, std::string_view languageId = {});
cutefish::ui::Color badgeColor(std::string_view languageId);
cutefish::ui::Color styleColor(SyntaxStyle style, bool darkMode);

// Highlights one line given previous line's end state; returns end state.
State highlight(const SyntaxLanguage* language, std::string_view text, State state,
                std::vector<SyntaxSpan>* spans);

} // namespace Syntax
