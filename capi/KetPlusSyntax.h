#ifndef KETPLUS_SYNTAX_H
#define KETPLUS_SYNTAX_H

// C interface to the KetPlus syntax highlighter, for callers that do not speak C++ (Swift).

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// What a stretch of code is; ketplus::syntax::Token has the same values.
enum {
    KPSyntaxTokenPlain = 0,
    KPSyntaxTokenKeyword = 1,
    KPSyntaxTokenString = 2,
    KPSyntaxTokenNumber = 3,
    KPSyntaxTokenType = 4,
    KPSyntaxTokenComment = 5,
    KPSyntaxTokenAttribute = 6,
    KPSyntaxTokenDanger = 7,
    KPSyntaxTokenAdded = 8,
    KPSyntaxTokenChanged = 9,
    KPSyntaxTokenStrong = 10,
    KPSyntaxTokenSecondary = 11,
    KPSyntaxTokenDeclaration = 12, // shown as a keyword by callers that do not tell them apart
    // Identifiers placed by their neighbours; plain text for callers that do not tell them apart.
    KPSyntaxTokenFunction = 13,
    KPSyntaxTokenProperty = 14,
    KPSyntaxTokenConstant = 15,
    KPSyntaxTokenParameter = 16, // plain text for callers that do not tell it apart
};

enum {
    KPSyntaxFlagBold = 1,
    KPSyntaxFlagItalic = 2,
};

// UTF-8 byte offsets into the highlighted text, on character boundaries.
typedef struct KPSyntaxRun {
    uint32_t start;
    uint32_t length;
    uint8_t token;
    uint8_t flags;
} KPSyntaxRun;

// The syntax the desktop editor picks for a file path, such as "c-cpp" or "plain". Static
// storage; never null.
const char* kp_syntax_name_for_path(const char* path);

// The tokens of UTF-8 `text` read as the named syntax, other than plain ones, in order. On
// success returns 0 and hands over `*runs` (null when there are none), which the caller frees
// with kp_syntax_runs_free. Returns nonzero for an unknown syntax, text too long for 32-bit
// offsets, or a failure while lexing.
int kp_syntax_highlight(const char* syntax, const char* text, size_t length, KPSyntaxRun** runs,
                        size_t* count);

void kp_syntax_runs_free(KPSyntaxRun* runs);

#ifdef __cplusplus
}
#endif

#endif
