#include "prx/libSceIcu/libSceIcu.hpp"
#include "prx/libc/include/ApplicationHeap.hpp"
#include "prx/libc/include/Shutdown.hpp"
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <stdexcept>

namespace {

void Require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

int g_customFromCalls = 0;

void APS5_VABI CustomFromU(const void* ctx, Icu::ConverterFromUnicodeArgs* args, const char16_t*, std::int32_t,
                           std::int32_t, std::int32_t reason, std::int32_t* err) {
    if (reason <= 2 && ctx) {
        ++g_customFromCalls;
        *err = 0;
        ucnv_cbFromUWriteBytes(args, "!", 1, 0, err);
    }
}

void TestUtf8AndLatin1() {
    std::int32_t status = 0;
    UConverter* utf8 = ucnv_open("UTF-8", &status);
    Require(status == 0 && utf8 != nullptr, "ucnv_open UTF-8 failed");
    const char* name = ucnv_getName(utf8, &status);
    Require(status == 0 && name && std::strcmp(name, "UTF-8") == 0, "ucnv_getName mismatch");
    Require(ucnv_getMinCharSize_nid_postfix(utf8) == 1, "UTF-8 min char size mismatch");
    Require(ucnv_getMaxCharSize_nid_postfix(utf8) == 3, "UTF-8 max char size mismatch");
    Require(ucnv_getType_nid_postfix(utf8) == 4, "UTF-8 type mismatch");
    Require(ucnv_isAmbiguous_nid_postfix(utf8) == 0, "UTF-8 ambiguous mismatch");
    Require(ucnv_isFixedWidth_nid_postfix(utf8, &status) == 0 && status == 0, "UTF-8 fixed width mismatch");

    const char16_t src16[] = u"Merhaba \u00e7\u011f\u0131\u00f6\u015f\u00fc";
    char utf8Buf[64]{};
    const auto bytesLen = ucnv_fromUChars_nid_postfix(utf8, utf8Buf, sizeof(utf8Buf), src16, -1, &status);
    Require(status == 0 && bytesLen > 8, "ucnv_fromUChars failed");

    char16_t roundtrip[64]{};
    const auto u16Len = ucnv_toUChars(utf8, roundtrip, 64, utf8Buf, bytesLen, &status);
    Require(status == 0 && u16Len == static_cast<std::int32_t>(std::char_traits<char16_t>::length(src16)),
            "ucnv_toUChars length mismatch");
    Require(std::memcmp(roundtrip, src16, static_cast<std::size_t>(u16Len) * sizeof(char16_t)) == 0,
            "ucnv roundtrip mismatch");

    const char* cursor = utf8Buf;
    const char* limit = utf8Buf + bytesLen;
    Require(ucnv_getNextUChar_nid_postfix(utf8, &cursor, limit, &status) == 'M' && status == 0, "getNextUChar failed");
    ucnv_reset(utf8);
    ucnv_resetFromUnicode_nid_postfix(utf8);
    ucnv_resetToUnicode_nid_postfix(utf8);
    Require(ucnv_fromUCountPending_nid_postfix(utf8, &status) == 0 && status == 0, "fromUCountPending mismatch");
    Require(ucnv_toUCountPending_nid_postfix(utf8, &status) == 0 && status == 0, "toUCountPending mismatch");

    char converted[64]{};
    const auto convLen = ucnv_convert_nid_postfix("ISO-8859-1", "UTF-8", converted, sizeof(converted), "Hello", 5, &status);
    Require(status == 0 && convLen == 5 && std::memcmp(converted, "Hello", 5) == 0, "ucnv_convert failed");

    char algoOut[64]{};
    const auto algoLen = ucnv_fromAlgorithmic_nid_postfix(utf8, 4, algoOut, sizeof(algoOut), "Test", 4, &status);
    Require(status == 0 && algoLen == 4 && std::memcmp(algoOut, "Test", 4) == 0, "ucnv_fromAlgorithmic failed");

    UConverter* latin1 = ucnv_open("ISO-8859-1", &status);
    Require(status == 0 && latin1 != nullptr, "ucnv_open ISO-8859-1 failed");
    ucnv_setFallback(latin1, 1);
    Require(ucnv_usesFallback_nid_postfix(latin1) == 1, "ucnv_setFallback mismatch");
    ucnv_setSubstChars(latin1, "?", 1, &status);
    Require(status == 0, "ucnv_setSubstChars failed");
    char sub[8]{};
    std::int8_t subLen = sizeof(sub);
    ucnv_getSubstChars_nid_postfix(latin1, sub, &subLen, &status);
    Require(status == 0 && subLen == 1 && sub[0] == '?', "ucnv_getSubstChars mismatch");

    int tag = 1;
    Icu::ConverterFromUCallback prev = nullptr;
    const void* prevCtx = nullptr;
    ucnv_setFromUCallBack(latin1, CustomFromU, &tag, &prev, &prevCtx, &status);
    Require(status == 0 && prev == UCNV_FROM_U_CALLBACK_SUBSTITUTE_nid_postfix, "ucnv_setFromUCallBack prev mismatch");
    Icu::ConverterFromUCallback cur = nullptr;
    const void* curCtx = nullptr;
    ucnv_getFromUCallBack_nid_postfix(latin1, &cur, &curCtx);
    Require(cur == CustomFromU && curCtx == &tag, "ucnv_getFromUCallBack mismatch");

    const char16_t nonLatin1[] = {u'A', 0x2603, u'B'};
    char outLatin1[16]{};
    const auto latLen = ucnv_fromUChars_nid_postfix(latin1, outLatin1, sizeof(outLatin1), nonLatin1, 3, &status);
    Require(status == 0 && latLen == 3 && std::strcmp(outLatin1, "A!B") == 0 && g_customFromCalls == 1,
            "custom FromU callback failed");

    char exOut[32]{};
    char* exTarget = exOut;
    const char* exSrc = "ABC";
    char16_t pivot[16]{};
    char16_t* pSrc = pivot;
    char16_t* pTgt = pivot;
    ucnv_convertEx(latin1, utf8, &exTarget, exOut + sizeof(exOut), &exSrc, exSrc + 3, pivot, &pSrc, &pTgt, pivot + 16, 1, 1, &status);
    Require(status == 0 && (exTarget - exOut) == 3 && std::memcmp(exOut, "ABC", 3) == 0, "ucnv_convertEx failed");

    std::int32_t cloneSize = 0;
    Require(ucnv_safeClone_nid_postfix(utf8, nullptr, &cloneSize, &status) == nullptr && status == 0 && cloneSize > 0,
            "ucnv_safeClone preflight failed");
    UConverter* cloned = ucnv_safeClone_nid_postfix(utf8, nullptr, nullptr, &status);
    Require(status <= 0 && cloned != nullptr, "ucnv_safeClone heap failed");
    ucnv_close(cloned);

    ucnv_close(latin1);
    ucnv_close(utf8);
    static_cast<void>(ucnv_flushCache_nid_postfix());
    ucnv_enableCleanup_nid_postfix();
}

}

int main() {
    try {
        ApplicationHeapInitialize_nid_no_patch(ApplicationEmptyProcessParameters_nid_no_patch());
        TestUtf8AndLatin1();
        LibcRunShutdown_nid_postfix();
        return 0;
    } catch (const std::exception& error) {
        std::fprintf(stderr, "%s\n", error.what());
        try { LibcRunShutdown_nid_postfix(); }
        catch (...) {}
        return 1;
    }
}
