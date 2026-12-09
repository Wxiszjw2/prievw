// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#include "syntax.h"

#include "base/mime_database.h"
#include "base/strings.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <filesystem>
#include <fnmatch.h>
#include <fstream>
#include <unordered_set>
#include <utility>

namespace fs = std::filesystem;
namespace strings = cutefish::base::strings;

struct SyntaxLanguage
{
    enum Kind {
        Code,
        Markdown,
        Diff,
        Ini,
        Yaml,
        Markup,
        Json,
        Log,
        Plain,
    };

    struct WordHash
    {
        using is_transparent = void;
        size_t operator()(std::string_view word) const { return std::hash<std::string_view> {}(word); }
    };
    using WordSet = std::unordered_set<std::string, WordHash, std::equal_to<>>;

    std::string id;
    std::string name;
    std::string badge;
    Kind kind = Code;
    std::vector<std::string> patterns;
    std::vector<std::string> interpreters;
    std::vector<std::string> mimeTypes;
    std::vector<std::string> lineComments;
    std::vector<std::pair<std::string, std::string>> blockComments;
    std::string quotes;
    std::vector<std::string> multilineQuotes;
    WordSet keywords;
    WordSet types;
    WordSet constants;
    bool caseInsensitive = false;
    bool hashPreprocessor = false;
    bool dollarVariables = false;
    bool decorators = false;
    bool functions = true;
};

using WordSet = SyntaxLanguage::WordSet;

static WordSet words(const char* list)
{
    WordSet result;
    for (std::string& word : strings::split(list, ' ', strings::SplitBehavior::SkipEmptyParts))
        result.insert(std::move(word));
    return result;
}

static void addWords(WordSet& set, const char* list)
{
    WordSet more = words(list);
    set.merge(more);
}

static std::vector<SyntaxLanguage> makeLanguages()
{
    std::vector<SyntaxLanguage> list;
    const std::pair<std::string, std::string> cComment {"/*", "*/"};
    const std::vector<std::string> slashes {"//"};
    const std::vector<std::string> hash {"#"};
    const WordSet cTypes = words(
            "void bool char short int long float double signed unsigned auto size_t ssize_t "
            "int8_t int16_t int32_t int64_t uint8_t uint16_t uint32_t uint64_t wchar_t "
            "char8_t char16_t char32_t intptr_t uintptr_t ptrdiff_t FILE");

    {
        SyntaxLanguage l;
        l.id = "c";
        l.name = "C";
        l.badge = "C";
        l.patterns = {"*.c", "*.h"};
        l.mimeTypes = {"text/x-csrc", "text/x-chdr"};
        l.lineComments = slashes;
        l.blockComments = {cComment};
        l.quotes = "\"'";
        l.keywords = words(
                "break case const continue default do else enum extern for goto if inline register restrict "
                "return sizeof static struct switch typedef union volatile while _Bool _Atomic _Generic "
                "_Noreturn _Static_assert _Thread_local alignas alignof static_assert thread_local typeof");
        l.types = cTypes;
        l.constants = words("NULL true false EOF stdin stdout stderr nullptr");
        l.hashPreprocessor = true;
        list.push_back(l);
    }
    {
        SyntaxLanguage l = list.front();
        l.id = "cpp";
        l.name = "C++";
        l.badge = "C++";
        l.patterns = {"*.cpp", "*.cc", "*.cxx", "*.c++", "*.hpp", "*.hh", "*.hxx", "*.h++", "*.ipp", "*.tpp", "*.inl"};
        l.mimeTypes = {"text/x-c++src", "text/x-c++hdr"};
        addWords(l.keywords,
                 "alignas and asm catch class co_await co_return co_yield concept consteval constexpr constinit "
                 "const_cast decltype delete dynamic_cast explicit export final friend mutable namespace new "
                 "noexcept not operator or override private protected public reinterpret_cast requires "
                 "static_cast template this throw try typeid typename using virtual xor emit signals slots "
                 "Q_OBJECT Q_PROPERTY Q_INVOKABLE Q_SIGNALS Q_SLOTS Q_EMIT");
        addWords(l.types,
                 "std string string_view wstring vector map set unordered_map unordered_set unique_ptr shared_ptr "
                 "optional variant span array deque list pair tuple");
        list.push_back(l);
    }
    {
        SyntaxLanguage l;
        l.id = "csharp";
        l.name = "C#";
        l.badge = "C#";
        l.patterns = {"*.cs", "*.csx"};
        l.mimeTypes = {"text/x-csharp"};
        l.lineComments = slashes;
        l.blockComments = {cComment};
        l.quotes = "\"'";
        l.multilineQuotes = {"\"\"\""};
        l.keywords = words(
                "abstract as base break case catch checked class const continue default delegate do else enum "
                "event explicit extern finally fixed for foreach goto if implicit in interface internal is lock "
                "namespace new operator out override params private protected public readonly ref return sealed "
                "sizeof stackalloc static struct switch this throw try typeof unchecked unsafe using virtual "
                "volatile while async await yield var dynamic global partial record init with required scoped "
                "file get set value add remove where select from group into orderby let join on equals");
        l.types = words(
                "bool byte sbyte char decimal double float int uint nint nuint long ulong short ushort object "
                "string void Task ValueTask List Dictionary HashSet IEnumerable Span ReadOnlySpan");
        l.constants = words("true false null default");
        l.hashPreprocessor = true;
        l.decorators = true;
        list.push_back(l);
    }
    {
        SyntaxLanguage l;
        l.id = "python";
        l.name = "Python";
        l.badge = "PY";
        l.patterns = {"*.py", "*.pyw", "*.pyi", "SConstruct", "SConscript"};
        l.interpreters = {"python", "python2", "python3"};
        l.mimeTypes = {"text/x-python", "text/x-python3"};
        l.lineComments = hash;
        l.quotes = "\"'";
        l.multilineQuotes = {"\"\"\"", "'''"};
        l.keywords = words(
                "and as assert async await break class continue def del elif else except finally for from "
                "global if import in is lambda nonlocal not or pass raise return try while with yield match case");
        l.types = words("int float str bytes bool list dict set tuple object type complex frozenset bytearray");
        l.constants = words(
                "None True False self cls __name__ __main__ __init__ print len range open super isinstance");
        l.decorators = true;
        list.push_back(l);
    }
    {
        SyntaxLanguage l;
        l.id = "javascript";
        l.name = "JavaScript";
        l.badge = "JS";
        l.patterns = {"*.js", "*.mjs", "*.cjs", "*.jsx"};
        l.interpreters = {"node", "nodejs", "gjs"};
        l.mimeTypes = {"application/javascript", "text/javascript"};
        l.lineComments = slashes;
        l.blockComments = {cComment};
        l.quotes = "\"'";
        l.multilineQuotes = {"`"};
        l.keywords = words(
                "async await break case catch class const continue debugger default delete do else export "
                "extends finally for from function get if import in instanceof let new of return set static "
                "super switch this throw try typeof var void while with yield");
        l.constants = words("true false null undefined NaN Infinity console window document globalThis");
        list.push_back(l);
    }
    {
        SyntaxLanguage l = list.back();
        l.id = "typescript";
        l.name = "TypeScript";
        l.badge = "TS";
        l.patterns = {"*.ts", "*.tsx", "*.mts", "*.cts"};
        l.interpreters = {"deno", "ts-node"};
        l.mimeTypes = {"application/x-typescript", "text/x-typescript"};
        addWords(l.keywords,
                 "abstract as declare enum implements interface keyof namespace private protected public "
                 "readonly type satisfies infer is");
        l.types = words("any boolean number string symbol bigint never unknown object void");
        list.push_back(l);
    }
    {
        SyntaxLanguage l = list[4];
        l.id = "qml";
        l.name = "QML";
        l.badge = "QML";
        l.patterns = {"*.qml", "qmldir"};
        l.interpreters = {};
        l.mimeTypes = {"text/x-qml"};
        addWords(l.keywords, "property readonly required signal alias component pragma on default");
        l.types = words("int real double bool string var url color point size rect list date font");
        list.push_back(l);
    }
    {
        SyntaxLanguage l;
        l.id = "java";
        l.name = "Java";
        l.badge = "JAVA";
        l.patterns = {"*.java"};
        l.mimeTypes = {"text/x-java"};
        l.lineComments = slashes;
        l.blockComments = {cComment};
        l.quotes = "\"'";
        l.multilineQuotes = {"\"\"\""};
        l.keywords = words(
                "abstract assert break case catch class const continue default do else enum extends final finally "
                "for goto if implements import instanceof interface native new package private protected public "
                "return static strictfp super switch synchronized this throw throws transient try void volatile "
                "while record sealed permits non-sealed yield var");
        l.types = words("boolean byte char double float int long short String Object List Map Set Optional");
        l.constants = words("true false null");
        l.decorators = true;
        list.push_back(l);
    }
    {
        SyntaxLanguage l = list.back();
        l.id = "kotlin";
        l.name = "Kotlin";
        l.badge = "KT";
        l.patterns = {"*.kt", "*.kts"};
        l.mimeTypes = {"text/x-kotlin"};
        addWords(l.keywords, "fun val var object companion data inner open override suspend inline infix operator "
                             "reified crossinline noinline when is as in out by constructor init");
        addWords(l.types, "Int Long Short Byte Double Float Boolean Char Unit Any Nothing String Pair");
        list.push_back(l);
    }
    {
        SyntaxLanguage l;
        l.id = "rust";
        l.name = "Rust";
        l.badge = "RS";
        l.patterns = {"*.rs"};
        l.mimeTypes = {"text/rust"};
        l.lineComments = slashes;
        l.blockComments = {cComment};
        l.quotes = "\"";
        l.keywords = words(
                "as async await break const continue crate dyn else enum extern fn for if impl in let loop match "
                "mod move mut pub ref return self Self static struct super trait type unsafe use where while");
        l.types = words("bool char f32 f64 i8 i16 i32 i64 i128 isize str u8 u16 u32 u64 u128 usize String Vec Option Result Box");
        l.constants = words("true false Some None Ok Err");
        l.decorators = true;
        list.push_back(l);
    }
    {
        SyntaxLanguage l;
        l.id = "go";
        l.name = "Go";
        l.badge = "GO";
        l.patterns = {"*.go"};
        l.mimeTypes = {"text/x-go"};
        l.lineComments = slashes;
        l.blockComments = {cComment};
        l.quotes = "\"'";
        l.multilineQuotes = {"`"};
        l.keywords = words(
                "break case chan const continue default defer else fallthrough for func go goto if import "
                "interface map package range return select struct switch type var");
        l.types = words("bool byte complex64 complex128 error float32 float64 int int8 int16 int32 int64 rune "
                        "string uint uint8 uint16 uint32 uint64 uintptr any comparable");
        l.constants = words("true false iota nil");
        list.push_back(l);
    }
    {
        SyntaxLanguage l;
        l.id = "php";
        l.name = "PHP";
        l.badge = "PHP";
        l.patterns = {"*.php", "*.phtml"};
        l.interpreters = {"php"};
        l.mimeTypes = {"application/x-php", "text/x-php"};
        l.lineComments = {"//", "#"};
        l.blockComments = {cComment};
        l.quotes = "\"'";
        l.keywords = words(
                "abstract and array as break callable case catch class clone const continue declare default do "
                "echo else elseif empty enddeclare endfor endforeach endif endswitch endwhile enum eval exit "
                "extends final finally fn for foreach function global goto if implements include include_once "
                "instanceof insteadof interface isset list match namespace new or print private protected public "
                "readonly require require_once return static switch throw trait try unset use var while xor yield");
        l.types = words("int float bool string array object callable iterable mixed void never self parent");
        l.constants = words("true false null TRUE FALSE NULL");
        l.dollarVariables = true;
        list.push_back(l);
    }
    {
        SyntaxLanguage l;
        l.id = "ruby";
        l.name = "Ruby";
        l.badge = "RB";
        l.patterns = {"*.rb", "*.rake", "Rakefile", "Gemfile"};
        l.interpreters = {"ruby"};
        l.mimeTypes = {"application/x-ruby", "text/x-ruby"};
        l.lineComments = hash;
        l.quotes = "\"'`";
        l.keywords = words(
                "BEGIN END alias and begin break case class def defined? do else elsif end ensure false for if "
                "in module next nil not or redo rescue retry return self super then true undef unless until "
                "when while yield require require_relative attr_accessor attr_reader attr_writer");
        l.constants = words("true false nil self __FILE__ __LINE__");
        l.dollarVariables = true;
        list.push_back(l);
    }
    {
        SyntaxLanguage l;
        l.id = "swift";
        l.name = "Swift";
        l.badge = "SWIFT";
        l.patterns = {"*.swift"};
        l.lineComments = slashes;
        l.blockComments = {cComment};
        l.quotes = "\"";
        l.multilineQuotes = {"\"\"\""};
        l.keywords = words(
                "associatedtype class deinit enum extension fileprivate func import init inout internal let open "
                "operator private protocol public rethrows static struct subscript typealias var break case "
                "continue default defer do else fallthrough for guard if in repeat return switch where while "
                "as Any catch false is nil self Self super throw throws true try async await actor");
        l.types = words("Int Double Float Bool String Character Array Dictionary Set Optional");
        l.constants = words("true false nil self");
        l.decorators = true;
        list.push_back(l);
    }
    {
        SyntaxLanguage l;
        l.id = "dart";
        l.name = "Dart";
        l.badge = "DART";
        l.patterns = {"*.dart"};
        l.lineComments = slashes;
        l.blockComments = {cComment};
        l.quotes = "\"'";
        l.multilineQuotes = {"\"\"\"", "'''"};
        l.keywords = words(
                "abstract as assert async await break case catch class const continue covariant default deferred "
                "do dynamic else enum export extends extension external factory false final finally for Function "
                "get hide if implements import in interface is late library mixin new null on operator part "
                "required rethrow return set show static super switch sync this throw true try typedef var void "
                "while with yield");
        l.types = words("int double num bool String List Map Set Future Stream Widget BuildContext");
        l.constants = words("true false null");
        l.decorators = true;
        list.push_back(l);
    }
    {
        SyntaxLanguage l;
        l.id = "lua";
        l.name = "Lua";
        l.badge = "LUA";
        l.patterns = {"*.lua"};
        l.interpreters = {"lua", "luajit"};
        l.lineComments = {"--"};
        l.blockComments = {{"--[[", "]]"}};
        l.quotes = "\"'";
        l.keywords = words("and break do else elseif end false for function goto if in local nil not or repeat return then true until while");
        l.constants = words("true false nil _G");
        list.push_back(l);
    }
    {
        SyntaxLanguage l;
        l.id = "sh";
        l.name = "Shell";
        l.badge = "SH";
        l.patterns = {"*.sh", "*.bash", "*.zsh", "*.ksh", "*.fish", ".bashrc", ".zshrc", ".profile", "PKGBUILD"};
        l.interpreters = {"sh", "bash", "zsh", "dash", "ksh", "fish"};
        l.mimeTypes = {"application/x-shellscript", "text/x-shellscript"};
        l.lineComments = hash;
        l.quotes = "\"'`";
        l.keywords = words(
                "if then else elif fi case esac for while until do done in function select time coproc "
                "break continue return exit export local readonly declare typeset unset source eval exec");
        l.constants = words("true false");
        l.dollarVariables = true;
        list.push_back(l);
    }
    {
        SyntaxLanguage l;
        l.id = "sql";
        l.name = "SQL";
        l.badge = "SQL";
        l.patterns = {"*.sql"};
        l.mimeTypes = {"application/sql", "text/x-sql"};
        l.lineComments = {"--"};
        l.blockComments = {cComment};
        l.quotes = "'\"";
        l.caseInsensitive = true;
        l.keywords = words(
                "select from where and or not in is null as join inner left right outer full cross on group by "
                "having order asc desc limit offset union all distinct insert into values update set delete "
                "create alter drop table index view trigger database schema primary key foreign references "
                "constraint unique check default case when then else end exists between like ilike begin commit rollback");
        l.types = words("int integer bigint smallint text varchar char boolean bool date datetime timestamp float double decimal numeric blob json jsonb");
        l.constants = words("true false null current_timestamp current_date");
        list.push_back(l);
    }
    {
        SyntaxLanguage l;
        l.id = "css";
        l.name = "CSS";
        l.badge = "CSS";
        l.patterns = {"*.css", "*.scss", "*.sass", "*.less", "*.qss"};
        l.mimeTypes = {"text/css"};
        l.blockComments = {cComment};
        l.quotes = "\"'";
        l.keywords = words("!important @media @import @keyframes @font-face @supports @layer from to");
        l.constants = words("inherit initial unset none auto normal bold italic block inline flex grid hidden visible solid dashed");
        l.functions = false;
        list.push_back(l);
    }
    {
        SyntaxLanguage l;
        l.id = "cmake";
        l.name = "CMake";
        l.badge = "CMAKE";
        l.patterns = {"CMakeLists.txt", "*.cmake", "*.cmake.in"};
        l.lineComments = hash;
        l.quotes = "\"";
        l.caseInsensitive = true;
        l.dollarVariables = true;
        l.keywords = words(
                "cmake_minimum_required project add_executable add_library target_link_libraries "
                "target_include_directories target_compile_definitions target_compile_options find_package "
                "pkg_check_modules set unset option if elseif else endif foreach endforeach while endwhile "
                "function endfunction macro endmacro include add_subdirectory install message file string list");
        l.constants = words("ON OFF TRUE FALSE YES NO PUBLIC PRIVATE INTERFACE REQUIRED STATIC SHARED MODULE");
        list.push_back(l);
    }
    {
        SyntaxLanguage l;
        l.id = "makefile";
        l.name = "Makefile";
        l.badge = "MAKE";
        l.patterns = {"Makefile", "makefile", "GNUmakefile", "*.mk"};
        l.lineComments = hash;
        l.quotes = "\"'";
        l.dollarVariables = true;
        l.keywords = words("ifeq ifneq ifdef ifndef else endif include -include export override define endef");
        list.push_back(l);
    }
    {
        SyntaxLanguage l;
        l.id = "markdown";
        l.name = "Markdown";
        l.badge = "MD";
        l.kind = SyntaxLanguage::Markdown;
        l.patterns = {"*.md", "*.markdown", "*.mkd"};
        l.mimeTypes = {"text/markdown"};
        list.push_back(l);
    }
    {
        SyntaxLanguage l;
        l.id = "html";
        l.name = "HTML";
        l.badge = "HTML";
        l.kind = SyntaxLanguage::Markup;
        l.patterns = {"*.html", "*.htm", "*.xhtml"};
        l.mimeTypes = {"text/html", "application/xhtml+xml"};
        list.push_back(l);
    }
    {
        SyntaxLanguage l;
        l.id = "xml";
        l.name = "XML";
        l.badge = "XML";
        l.kind = SyntaxLanguage::Markup;
        l.patterns = {"*.xml", "*.ui", "*.qrc", "*.csproj", "*.vcxproj", "*.plist"};
        l.mimeTypes = {"application/xml", "text/xml"};
        list.push_back(l);
    }
    {
        SyntaxLanguage l;
        l.id = "json";
        l.name = "JSON";
        l.badge = "JSON";
        l.kind = SyntaxLanguage::Json;
        l.patterns = {"*.json", "*.jsonc", "*.json5", "*.jsonl"};
        l.mimeTypes = {"application/json", "text/json"};
        l.lineComments = slashes;
        l.blockComments = {cComment};
        l.quotes = "\"'";
        l.constants = words("true false null");
        l.functions = false;
        list.push_back(l);
    }
    {
        SyntaxLanguage l;
        l.id = "yaml";
        l.name = "YAML";
        l.badge = "YAML";
        l.kind = SyntaxLanguage::Yaml;
        l.patterns = {"*.yaml", "*.yml", ".clang-format", ".clang-tidy"};
        l.mimeTypes = {"application/yaml", "text/yaml", "application/x-yaml"};
        l.lineComments = hash;
        l.quotes = "\"'";
        l.constants = words("true false yes no on off null");
        l.functions = false;
        list.push_back(l);
    }
    {
        SyntaxLanguage l;
        l.id = "toml";
        l.name = "TOML";
        l.badge = "TOML";
        l.kind = SyntaxLanguage::Ini;
        l.patterns = {"*.toml", "Cargo.lock", "Pipfile"};
        l.mimeTypes = {"application/toml", "text/x-toml"};
        l.lineComments = hash;
        l.quotes = "\"'";
        l.multilineQuotes = {"\"\"\"", "'''"};
        l.constants = words("true false");
        l.functions = false;
        list.push_back(l);
    }
    {
        SyntaxLanguage l;
        l.id = "ini";
        l.name = "Config";
        l.badge = "CFG";
        l.kind = SyntaxLanguage::Ini;
        l.patterns = {"*.ini", "*.conf", "*.cfg", "*.desktop", "*.service", "*.env", ".env*"};
        l.constants = words("true false yes no on off");
        list.push_back(l);
    }
    {
        SyntaxLanguage l;
        l.id = "diff";
        l.name = "Diff";
        l.badge = "DIFF";
        l.kind = SyntaxLanguage::Diff;
        l.patterns = {"*.diff", "*.patch", "*.rej"};
        l.mimeTypes = {"text/x-patch"};
        list.push_back(l);
    }
    {
        SyntaxLanguage l;
        l.id = "log";
        l.name = "Log";
        l.badge = "LOG";
        l.kind = SyntaxLanguage::Log;
        l.patterns = {"*.log"};
        list.push_back(l);
    }
    {
        SyntaxLanguage l;
        l.id = "text";
        l.name = "Plain Text";
        l.badge = "TXT";
        l.kind = SyntaxLanguage::Plain;
        l.patterns = {"*.txt", "*.csv", "*.tsv", "*.rst", "*.tex", "README", "LICENSE", "AUTHORS", "CHANGELOG"};
        l.mimeTypes = {"text/plain", "text/csv", "text/tab-separated-values"};
        list.push_back(l);
    }
    return list;
}

static const std::vector<SyntaxLanguage>& allLanguages()
{
    static const std::vector<SyntaxLanguage> langs = makeLanguages();
    return langs;
}

static bool matchesPattern(const std::string& pattern, const std::string& name)
{
    return ::fnmatch(pattern.c_str(), name.c_str(), FNM_CASEFOLD) == 0;
}

static bool isWordStartByte(unsigned char c)
{
    return std::isalpha(c) || c == '_' || c >= 0x80;
}

static bool isWordCharByte(unsigned char c)
{
    return isWordStartByte(c) || std::isdigit(c);
}

static void addSpan(std::vector<SyntaxSpan>* spans, int start, int length, SyntaxStyle style)
{
    if (length <= 0 || style == SyntaxStyle::Normal)
        return;
    if (!spans->empty()) {
        SyntaxSpan& last = spans->back();
        if (last.style == style && last.start + last.length == start) {
            last.length += length;
            return;
        }
    }
    spans->push_back({start, length, style});
}

static int scanString(std::string_view text, int i, std::string_view close,
                      std::vector<SyntaxSpan>* spans, int start, bool escapes = true)
{
    const int size = int(text.size());
    while (i < size) {
        if (escapes && text[size_t(i)] == '\\' && i + 1 < size) {
            addSpan(spans, start, i - start, SyntaxStyle::String);
            addSpan(spans, i, 2, SyntaxStyle::Escape);
            i += 2;
            start = i;
            continue;
        }
        if (text.substr(size_t(i)).starts_with(close)) {
            addSpan(spans, start, i + int(close.size()) - start, SyntaxStyle::String);
            return i + int(close.size());
        }
        ++i;
    }
    addSpan(spans, start, size - start, SyntaxStyle::String);
    return -1;
}

static int scanNumber(std::string_view text, int i)
{
    const int size = int(text.size());
    const int begin = i;
    const bool hex = size - begin >= 2 && text[size_t(begin)] == '0'
            && (text[size_t(begin) + 1] == 'x' || text[size_t(begin) + 1] == 'X');
    while (i < size) {
        const unsigned char c = static_cast<unsigned char>(text[size_t(i)]);
        if (std::isalnum(c) || c == '_' || c == '.') {
            ++i;
        } else if ((c == '+' || c == '-') && i > begin
                   && (text[size_t(i) - 1] == 'e' || text[size_t(i) - 1] == 'E') && !hex) {
            ++i;
        } else {
            break;
        }
    }
    return i;
}

static int skipSpace(std::string_view text, int i)
{
    const int size = int(text.size());
    while (i < size && (text[size_t(i)] == ' ' || text[size_t(i)] == '\t'))
        ++i;
    return i;
}

static int skipWord(std::string_view text, int i)
{
    const int size = int(text.size());
    while (i < size && isWordCharByte(static_cast<unsigned char>(text[size_t(i)])))
        ++i;
    return i;
}

static Syntax::State highlightCode(const SyntaxLanguage& l, std::string_view text, Syntax::State state,
                                   std::vector<SyntaxSpan>* spans)
{
    static constexpr int kMultilineBase = 16;
    const int size = int(text.size());
    int i = 0;

    if (state > 0 && state < kMultilineBase && size_t(state - 1) < l.blockComments.size()) {
        const std::string& close = l.blockComments[size_t(state - 1)].second;
        const size_t end = text.find(close);
        if (end == std::string_view::npos) {
            addSpan(spans, 0, size, SyntaxStyle::Comment);
            return state;
        }
        i = int(end + close.size());
        addSpan(spans, 0, i, SyntaxStyle::Comment);
        state = 0;
    } else if (state >= kMultilineBase && size_t(state - kMultilineBase) < l.multilineQuotes.size()) {
        const std::string& close = l.multilineQuotes[size_t(state - kMultilineBase)];
        const int end = scanString(text, 0, close, spans, 0);
        if (end < 0)
            return state;
        i = end;
        state = 0;
    }

    const int firstNonSpace = skipSpace(text, 0);
    if (l.hashPreprocessor && firstNonSpace < size && text[size_t(firstNonSpace)] == '#' && i == 0) {
        int end = skipWord(text, skipSpace(text, firstNonSpace + 1));
        addSpan(spans, firstNonSpace, end - firstNonSpace, SyntaxStyle::Preprocessor);
        const size_t open = text.find('<', size_t(end));
        if (text.substr(size_t(firstNonSpace)).find("include") != std::string_view::npos
            && open != std::string_view::npos) {
            const size_t close = text.find('>', open);
            if (close != std::string_view::npos && close > open) {
                addSpan(spans, int(open), int(close - open + 1), SyntaxStyle::String);
                end = int(close + 1);
            }
        }
        i = end;
    }

    if (l.id == "makefile" && i == 0 && firstNonSpace == 0) {
        const size_t colon = text.find(':');
        if (colon != std::string_view::npos && colon > 0
            && text.substr(0, colon).find('=') == std::string_view::npos && text[0] != '\t'
            && (colon + 1 >= size_t(size) || text[colon + 1] != '=')) {
            addSpan(spans, 0, int(colon), SyntaxStyle::Function);
            i = int(colon);
        }
    }

    const bool css = l.id == "css";
    while (i < size) {
        const unsigned char uc = static_cast<unsigned char>(text[size_t(i)]);
        const char c = char(uc);

        bool matched = false;
        for (const std::string& marker : l.lineComments) {
            if (text.substr(size_t(i)).starts_with(marker)) {
                if (marker == "#" && l.dollarVariables && i > 0
                    && !std::isspace(static_cast<unsigned char>(text[size_t(i) - 1])))
                    continue;
                addSpan(spans, i, size - i, SyntaxStyle::Comment);
                return 0;
            }
        }
        for (size_t b = 0; b < l.blockComments.size(); ++b) {
            if (text.substr(size_t(i)).starts_with(l.blockComments[b].first)) {
                const size_t after = size_t(i) + l.blockComments[b].first.size();
                const size_t end = text.find(l.blockComments[b].second, after);
                if (end == std::string_view::npos) {
                    addSpan(spans, i, size - i, SyntaxStyle::Comment);
                    return int(b) + 1;
                }
                const int stop = int(end + l.blockComments[b].second.size());
                addSpan(spans, i, stop - i, SyntaxStyle::Comment);
                i = stop;
                matched = true;
                break;
            }
        }
        if (matched)
            continue;

        for (size_t q = 0; q < l.multilineQuotes.size(); ++q) {
            const std::string& quote = l.multilineQuotes[q];
            if (text.substr(size_t(i)).starts_with(quote)) {
                const int end = scanString(text, i + int(quote.size()), quote, spans, i);
                if (end < 0)
                    return kMultilineBase + int(q);
                i = end;
                matched = true;
                break;
            }
        }
        if (matched)
            continue;

        if (l.quotes.find(c) != std::string::npos) {
            const bool escapes = !(l.id == "sh" && c == '\'');
            const int end = scanString(text, i + 1, std::string_view(&c, 1), spans, i, escapes);
            if (end < 0)
                return 0;
            i = end;
            continue;
        }

        if (l.dollarVariables && c == '$') {
            int end = i + 1;
            if (end < size && (text[size_t(end)] == '{' || text[size_t(end)] == '(')) {
                const char close = text[size_t(end)] == '{' ? '}' : ')';
                const size_t found = text.find(close, size_t(end + 1));
                end = found == std::string_view::npos ? size : int(found) + 1;
            } else {
                end = skipWord(text, end);
            }
            if (end > i + 1) {
                addSpan(spans, i, end - i, SyntaxStyle::Variable);
                i = end;
                continue;
            }
        }

        if (l.decorators && c == '@' && i + 1 < size && isWordStartByte(static_cast<unsigned char>(text[size_t(i) + 1]))) {
            int end = skipWord(text, i + 1);
            while (end + 1 < size && text[size_t(end)] == '.'
                   && isWordStartByte(static_cast<unsigned char>(text[size_t(end) + 1])))
                end = skipWord(text, end + 1);
            addSpan(spans, i, end - i, SyntaxStyle::Preprocessor);
            i = end;
            continue;
        }

        if (css && c == '#' && i + 1 < size && std::isxdigit(static_cast<unsigned char>(text[size_t(i) + 1]))) {
            int end = i + 1;
            while (end < size && std::isxdigit(static_cast<unsigned char>(text[size_t(end)])))
                ++end;
            addSpan(spans, i, end - i, SyntaxStyle::Number);
            i = end;
            continue;
        }

        if (std::isdigit(uc)) {
            const int end = scanNumber(text, i);
            addSpan(spans, i, end - i, SyntaxStyle::Number);
            i = end;
            continue;
        }

        if (isWordStartByte(uc) || (css && (c == '@' || c == '!')) || (c == '.' && l.id == "makefile")) {
            int end = i + 1;
            while (end < size) {
                const unsigned char wc = static_cast<unsigned char>(text[size_t(end)]);
                if (!isWordCharByte(wc) && !(css && wc == '-'))
                    break;
                ++end;
            }
            const std::string_view word = text.substr(size_t(i), size_t(end - i));
            const std::string folded = l.caseInsensitive ? strings::toAsciiLower(word) : std::string();
            const std::string_view key = l.caseInsensitive ? std::string_view(folded) : word;
            SyntaxStyle style = SyntaxStyle::Normal;
            if (l.keywords.contains(key))
                style = SyntaxStyle::Keyword;
            else if (l.types.contains(key))
                style = SyntaxStyle::Type;
            else if (l.constants.contains(key))
                style = SyntaxStyle::Constant;
            else if (l.kind == SyntaxLanguage::Json && text[size_t(skipSpace(text, end))] == ':')
                style = SyntaxStyle::Key;
            else if (l.functions && skipSpace(text, end) < size && text[size_t(skipSpace(text, end))] == '(')
                style = SyntaxStyle::Function;
            addSpan(spans, i, end - i, style);
            i = end;
            continue;
        }

        ++i;
    }
    return 0;
}

static Syntax::State highlightMarkdown(std::string_view text, Syntax::State state,
                                       std::vector<SyntaxSpan>* spans)
{
    const int size = int(text.size());
    const int first = skipSpace(text, 0);
    if (text.substr(size_t(first)).starts_with("```") || text.substr(size_t(first)).starts_with("~~~")) {
        addSpan(spans, 0, size, SyntaxStyle::Code);
        return state == 1 ? 0 : 1;
    }
    if (state == 1) {
        addSpan(spans, 0, size, SyntaxStyle::Code);
        return 1;
    }
    if (first < size && text[size_t(first)] == '#') {
        addSpan(spans, first, size - first, SyntaxStyle::Heading);
        return 0;
    }
    if (first < size && text[size_t(first)] == '>') {
        addSpan(spans, first, size - first, SyntaxStyle::Comment);
        return 0;
    }
    int i = 0;
    while (i < size) {
        if (text[size_t(i)] == '`') {
            const size_t end = text.find('`', size_t(i + 1));
            if (end != std::string_view::npos) {
                addSpan(spans, i, int(end) - i + 1, SyntaxStyle::Code);
                i = int(end) + 1;
                continue;
            }
        }
        if (text.substr(size_t(i)).starts_with("**")) {
            const size_t end = text.find("**", size_t(i + 2));
            if (end != std::string_view::npos) {
                addSpan(spans, i, int(end) - i + 2, SyntaxStyle::Strong);
                i = int(end) + 2;
                continue;
            }
        }
        ++i;
    }
    return 0;
}

static Syntax::State highlightMarkup(std::string_view text, Syntax::State state, std::vector<SyntaxSpan>* spans)
{
    const int size = int(text.size());
    int i = 0;
    while (i < size) {
        if (state == 1) {
            const size_t end = text.find("-->", size_t(i));
            if (end == std::string_view::npos) {
                addSpan(spans, i, size - i, SyntaxStyle::Comment);
                return 1;
            }
            const int stop = int(end) + 3;
            addSpan(spans, i, stop - i, SyntaxStyle::Comment);
            i = stop;
            state = 0;
            continue;
        }
        if (state == 2) {
            const char c = text[size_t(i)];
            if (c == '>') {
                addSpan(spans, i, 1, SyntaxStyle::Tag);
                ++i;
                state = 0;
            } else if (text.substr(size_t(i)).starts_with("/>") || text.substr(size_t(i)).starts_with("?>")) {
                addSpan(spans, i, 2, SyntaxStyle::Tag);
                i += 2;
                state = 0;
            } else if (c == '"' || c == '\'') {
                const int end = scanString(text, i + 1, std::string_view(&c, 1), spans, i, false);
                if (end < 0)
                    return 2;
                i = end;
            } else if (isWordStartByte(static_cast<unsigned char>(c)) || c == ':') {
                int end = i + 1;
                while (end < size) {
                    const char wc = text[size_t(end)];
                    if (!isWordCharByte(static_cast<unsigned char>(wc)) && wc != '-' && wc != ':' && wc != '.')
                        break;
                    ++end;
                }
                addSpan(spans, i, end - i, SyntaxStyle::Attribute);
                i = end;
            } else {
                ++i;
            }
            continue;
        }
        if (text.substr(size_t(i)).starts_with("<!--")) {
            state = 1;
            addSpan(spans, i, 4, SyntaxStyle::Comment);
            i += 4;
        } else if (text[size_t(i)] == '<' && i + 1 < size
                   && (isWordStartByte(static_cast<unsigned char>(text[size_t(i) + 1]))
                       || text[size_t(i) + 1] == '/' || text[size_t(i) + 1] == '!' || text[size_t(i) + 1] == '?')) {
            int end = i + 1;
            while (end < size) {
                const char ec = text[size_t(end)];
                if (!isWordCharByte(static_cast<unsigned char>(ec)) && ec != '/' && ec != '!' && ec != '?'
                    && ec != '-' && ec != ':' && ec != '.')
                    break;
                ++end;
            }
            addSpan(spans, i, end - i, SyntaxStyle::Tag);
            i = end;
            state = 2;
        } else {
            ++i;
        }
    }
    return state;
}

static Syntax::State highlightIni(const SyntaxLanguage& l, std::string_view text, Syntax::State state,
                                  std::vector<SyntaxSpan>* spans)
{
    if (state >= 16)
        return highlightCode(l, text, state, spans);
    const int size = int(text.size());
    const int i = skipSpace(text, 0);
    if (i >= size)
        return 0;
    const char first = text[size_t(i)];
    if (first == '#' || first == ';') {
        addSpan(spans, i, size - i, SyntaxStyle::Comment);
        return 0;
    }
    if (first == '[') {
        const size_t end = text.rfind(']');
        addSpan(spans, i, end != std::string_view::npos && int(end) > i ? int(end) - i + 1 : size - i,
                SyntaxStyle::Section);
        return 0;
    }
    size_t eq = text.find('=', size_t(i));
    if (eq == std::string_view::npos && l.id == "ini")
        eq = text.find(':', size_t(i));
    if (eq != std::string_view::npos && int(eq) > i) {
        addSpan(spans, i, int(eq) - i, SyntaxStyle::Key);
        if (l.id == "toml") {
            std::vector<SyntaxSpan> valueSpans;
            const Syntax::State end = highlightCode(l, text.substr(eq + 1), 0, &valueSpans);
            for (const SyntaxSpan& span : valueSpans)
                addSpan(spans, span.start + int(eq) + 1, span.length, span.style);
            return end;
        }
        const std::string_view value = strings::trimmed(text.substr(eq + 1));
        if (!value.empty()) {
            const int at = int(text.rfind(value));
            if (l.constants.contains(strings::toAsciiLower(value)))
                addSpan(spans, at, int(value.size()), SyntaxStyle::Constant);
            else if (std::isdigit(static_cast<unsigned char>(value[0])) || value[0] == '-')
                addSpan(spans, at, int(value.size()), SyntaxStyle::Number);
        }
    }
    return 0;
}

static void highlightDiff(std::string_view text, std::vector<SyntaxSpan>* spans)
{
    const int size = int(text.size());
    if (text.starts_with("+++") || text.starts_with("---") || text.starts_with("diff ")
        || text.starts_with("index "))
        addSpan(spans, 0, size, SyntaxStyle::DiffHeader);
    else if (text.starts_with("@@"))
        addSpan(spans, 0, size, SyntaxStyle::Function);
    else if (text.starts_with("+") || text.starts_with(">"))
        addSpan(spans, 0, size, SyntaxStyle::Added);
    else if (text.starts_with("-") || text.starts_with("<"))
        addSpan(spans, 0, size, SyntaxStyle::Removed);
}

namespace Syntax {

const SyntaxLanguage* language(std::string_view id)
{
    for (const SyntaxLanguage& l : allLanguages()) {
        if (l.id == id)
            return &l;
    }
    return nullptr;
}

std::string id(const SyntaxLanguage* language)
{
    return language ? language->id : std::string();
}

std::string name(std::string_view id)
{
    const SyntaxLanguage* l = language(id);
    return l ? l->name : std::string("Plain Text");
}

std::string detect(const std::string& fileName, std::string_view firstLine)
{
    const std::string baseName = fs::path(fileName).filename().string();
    for (const SyntaxLanguage& l : allLanguages()) {
        for (const std::string& pattern : l.patterns) {
            if (matchesPattern(pattern, baseName))
                return l.id;
        }
    }
    if (firstLine.starts_with("#!")) {
        const std::string line = strings::toAsciiLower(firstLine);
        for (const SyntaxLanguage& l : allLanguages()) {
            for (const std::string& interp : l.interpreters) {
                if (line.find(interp) != std::string::npos)
                    return l.id;
            }
        }
        return "sh";
    }
    if (strings::trimmed(firstLine).starts_with("<?xml"))
        return "xml";
    const std::string mime = cutefish::base::mime::typeForFileName(baseName);
    if (!mime.empty()) {
        for (const SyntaxLanguage& l : allLanguages()) {
            if (std::find(l.mimeTypes.begin(), l.mimeTypes.end(), mime) != l.mimeTypes.end())
                return l.id;
        }
        if (mime.starts_with("text/"))
            return "text";
    }
    return {};
}

bool isCodeOrTextFile(const std::string& path)
{
    if (path.empty())
        return false;
    const std::string baseName = fs::path(path).filename().string();
    for (const SyntaxLanguage& l : allLanguages()) {
        for (const std::string& pattern : l.patterns) {
            if (matchesPattern(pattern, baseName))
                return true;
        }
    }
    std::error_code error;
    if (!fs::is_regular_file(path, error))
        return false;
    const uintmax_t size = fs::file_size(path, error);
    if (error || size > 16u * 1024u * 1024u)
        return false;
    std::ifstream in(path, std::ios::binary);
    if (!in)
        return false;
    std::array<char, 4096> buf {};
    in.read(buf.data(), std::streamsize(buf.size()));
    const size_t n = size_t(in.gcount());
    if (n == 0) {
        const std::string mime = cutefish::base::mime::typeForFileName(baseName);
        return mime.starts_with("text/");
    }
    for (size_t i = 0; i < n; ++i) {
        if (buf[i] == '\0')
            return false;
    }
    const std::string_view firstLine(buf.data(), std::min(n, std::string_view(buf.data(), n).find('\n')));
    if (!detect(baseName, firstLine).empty())
        return true;
    // Check UTF-8 / printable text heuristic for extensionless scripts or configs.
    size_t nonPrintable = 0;
    for (size_t i = 0; i < n; ++i) {
        const unsigned char c = static_cast<unsigned char>(buf[i]);
        if (c < 0x20 && c != '\n' && c != '\r' && c != '\t')
            ++nonPrintable;
    }
    return nonPrintable == 0;
}

std::string shortBadge(const std::string& path, std::string_view languageId)
{
    std::string idStr(languageId);
    if (idStr.empty())
        idStr = detect(path);
    if (const SyntaxLanguage* l = language(idStr))
        return l->badge;
    std::string ext = fs::path(path).extension().string();
    if (!ext.empty() && ext[0] == '.')
        ext.erase(0, 1);
    for (char& c : ext)
        c = char(std::toupper(static_cast<unsigned char>(c)));
    if (ext.size() > 5)
        ext.resize(5);
    return ext.empty() ? std::string("CODE") : ext;
}

cutefish::ui::Color badgeColor(std::string_view languageId)
{
    using cutefish::ui::Color;
    if (languageId == "python")
        return Color::rgb(0x3572A5);
    if (languageId == "c")
        return Color::rgb(0x555555);
    if (languageId == "cpp")
        return Color::rgb(0xF34B7D);
    if (languageId == "csharp")
        return Color::rgb(0x178600);
    if (languageId == "javascript")
        return Color::rgb(0xE0A800);
    if (languageId == "typescript")
        return Color::rgb(0x3178C6);
    if (languageId == "rust")
        return Color::rgb(0xDEA584);
    if (languageId == "go")
        return Color::rgb(0x00ADD8);
    if (languageId == "java" || languageId == "kotlin")
        return Color::rgb(0xB07219);
    if (languageId == "php")
        return Color::rgb(0x4F5D95);
    if (languageId == "html" || languageId == "xml")
        return Color::rgb(0xE34C26);
    if (languageId == "css")
        return Color::rgb(0x563D7C);
    if (languageId == "sh")
        return Color::rgb(0x4EAA25);
    if (languageId == "sql")
        return Color::rgb(0xE38C00);
    return Color::rgb(0x5C6BC0);
}

cutefish::ui::Color styleColor(SyntaxStyle style, bool darkMode)
{
    using cutefish::ui::Color;
    if (darkMode) {
        switch (style) {
        case SyntaxStyle::Keyword:
            return Color::rgb(0xC678DD);
        case SyntaxStyle::Type:
            return Color::rgb(0xE5C07B);
        case SyntaxStyle::Constant:
            return Color::rgb(0xD19A66);
        case SyntaxStyle::String:
            return Color::rgb(0x98C379);
        case SyntaxStyle::Escape:
            return Color::rgb(0x56B6C2);
        case SyntaxStyle::Number:
            return Color::rgb(0xD19A66);
        case SyntaxStyle::Comment:
            return Color::rgb(0x7F848E);
        case SyntaxStyle::Preprocessor:
            return Color::rgb(0xC678DD);
        case SyntaxStyle::Function:
            return Color::rgb(0x61AFEF);
        case SyntaxStyle::Variable:
            return Color::rgb(0xE06C75);
        case SyntaxStyle::Heading:
            return Color::rgb(0x61AFEF);
        case SyntaxStyle::Emphasis:
            return Color::rgb(0xC678DD);
        case SyntaxStyle::Strong:
            return Color::rgb(0xE5C07B);
        case SyntaxStyle::Code:
            return Color::rgb(0x98C379);
        case SyntaxStyle::Link:
            return Color::rgb(0x56B6C2);
        case SyntaxStyle::Tag:
            return Color::rgb(0xE06C75);
        case SyntaxStyle::Attribute:
            return Color::rgb(0xD19A66);
        case SyntaxStyle::Key:
            return Color::rgb(0xE06C75);
        case SyntaxStyle::Section:
            return Color::rgb(0x61AFEF);
        case SyntaxStyle::Added:
            return Color::rgb(0x98C379);
        case SyntaxStyle::Removed:
            return Color::rgb(0xE06C75);
        case SyntaxStyle::DiffHeader:
            return Color::rgb(0x61AFEF);
        case SyntaxStyle::Error:
            return Color::rgb(0xE06C75);
        case SyntaxStyle::Warning:
            return Color::rgb(0xE5C07B);
        case SyntaxStyle::Normal:
            return Color::rgb(0xABB2BF);
        }
    } else {
        switch (style) {
        case SyntaxStyle::Keyword:
            return Color::rgb(0xA626A4);
        case SyntaxStyle::Type:
            return Color::rgb(0xC18401);
        case SyntaxStyle::Constant:
            return Color::rgb(0x986801);
        case SyntaxStyle::String:
            return Color::rgb(0x50A14F);
        case SyntaxStyle::Escape:
            return Color::rgb(0x0184BC);
        case SyntaxStyle::Number:
            return Color::rgb(0x986801);
        case SyntaxStyle::Comment:
            return Color::rgb(0x8C8E94);
        case SyntaxStyle::Preprocessor:
            return Color::rgb(0xA626A4);
        case SyntaxStyle::Function:
            return Color::rgb(0x4078F2);
        case SyntaxStyle::Variable:
            return Color::rgb(0xE45649);
        case SyntaxStyle::Heading:
            return Color::rgb(0x4078F2);
        case SyntaxStyle::Emphasis:
            return Color::rgb(0xA626A4);
        case SyntaxStyle::Strong:
            return Color::rgb(0xC18401);
        case SyntaxStyle::Code:
            return Color::rgb(0x50A14F);
        case SyntaxStyle::Link:
            return Color::rgb(0x0184BC);
        case SyntaxStyle::Tag:
            return Color::rgb(0xE45649);
        case SyntaxStyle::Attribute:
            return Color::rgb(0x986801);
        case SyntaxStyle::Key:
            return Color::rgb(0xE45649);
        case SyntaxStyle::Section:
            return Color::rgb(0x4078F2);
        case SyntaxStyle::Added:
            return Color::rgb(0x50A14F);
        case SyntaxStyle::Removed:
            return Color::rgb(0xE45649);
        case SyntaxStyle::DiffHeader:
            return Color::rgb(0x4078F2);
        case SyntaxStyle::Error:
            return Color::rgb(0xE45649);
        case SyntaxStyle::Warning:
            return Color::rgb(0xC18401);
        case SyntaxStyle::Normal:
            return Color::rgb(0x383A42);
        }
    }
    return Color::rgb(0x383A42);
}

State highlight(const SyntaxLanguage* language, std::string_view text, State state,
                std::vector<SyntaxSpan>* spans)
{
    if (!language)
        return 0;
    switch (language->kind) {
    case SyntaxLanguage::Code:
    case SyntaxLanguage::Json:
        return highlightCode(*language, text, state, spans);
    case SyntaxLanguage::Markdown:
        return highlightMarkdown(text, state, spans);
    case SyntaxLanguage::Markup:
        return highlightMarkup(text, state, spans);
    case SyntaxLanguage::Ini:
        return highlightIni(*language, text, state, spans);
    case SyntaxLanguage::Yaml:
        return highlightCode(*language, text, 0, spans);
    case SyntaxLanguage::Diff:
        highlightDiff(text, spans);
        return 0;
    case SyntaxLanguage::Log:
    case SyntaxLanguage::Plain:
        return 0;
    }
    return 0;
}

} // namespace Syntax
