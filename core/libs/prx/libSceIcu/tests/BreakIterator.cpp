#include "prx/libSceIcu/libSceIcu.hpp"
#include "prx/libc/include/ApplicationHeap.hpp"
#include "prx/libc/include/Shutdown.hpp"
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

void Require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

void TestWordAndNavigation() {
    std::int32_t status = 0;
    const char16_t text[] = u"Hello, world! 42";
    UBreakIterator* bi = ubrk_open(1, "en_US", text, -1, &status);
    Require(status <= 0 && bi != nullptr, "ubrk_open word failed");

    Require(ubrk_first(bi) == 0, "ubrk_first mismatch");
    Require(ubrk_current(bi) == 0, "ubrk_current mismatch");
    Require(ubrk_next(bi) == 5, "ubrk_next first word mismatch");
    Require(ubrk_getRuleStatus(bi) >= 200 && ubrk_getRuleStatus(bi) < 300, "ubrk_getRuleStatus word letter mismatch");

    std::int32_t vec[8]{};
    status = 0;
    const auto vecCount = ubrk_getRuleStatusVec_nid_postfix(bi, vec, 8, &status);
    Require(status == 0 && vecCount >= 1 && vec[0] == ubrk_getRuleStatus(bi), "ubrk_getRuleStatusVec mismatch");

    Require(ubrk_isBoundary(bi, 0) != 0, "ubrk_isBoundary(0) mismatch");
    Require(ubrk_isBoundary(bi, 2) == 0, "ubrk_isBoundary(2) mismatch");
    Require(ubrk_following(bi, 6) == 7, "ubrk_following mismatch");
    Require(ubrk_preceding(bi, 12) == 7, "ubrk_preceding mismatch");
    Require(ubrk_last(bi) == 16, "ubrk_last mismatch");
    Require(ubrk_previous(bi) == 14, "ubrk_previous mismatch");

    status = 0;
    const char* loc = ubrk_getLocaleByType_nid_postfix(bi, 1, &status);
    Require(status <= 0 && loc != nullptr, "ubrk_getLocaleByType failed");

    status = 0;
    std::int32_t cloneSize = 0;
    static_cast<void>(ubrk_safeClone_nid_postfix(bi, nullptr, &cloneSize, &status));
    Require(status <= 0 && cloneSize > 0, "ubrk_safeClone preflight failed");
    status = 0;
    UBreakIterator* cloned = ubrk_safeClone_nid_postfix(bi, nullptr, nullptr, &status);
    Require(status <= 0 && cloned != nullptr, "ubrk_safeClone failed");
    Require(ubrk_first(cloned) == 0 && ubrk_next(cloned) == 5, "cloned iterator behavior mismatch");
    ubrk_close(cloned);

    status = 0;
    const char16_t updated[] = u"AnyPS5 emulator";
    ubrk_setText(bi, updated, -1, &status);
    Require(status == 0 && ubrk_first(bi) == 0 && ubrk_next(bi) == 6, "ubrk_setText failed");
    ubrk_close(bi);
}

void TestAllBuiltinTypesAndRules() {
    for (std::int32_t type = 0; type < 5; ++type) {
        std::int32_t status = 0;
        const char16_t sample[] = u"First sentence. Second line!";
        UBreakIterator* bi = ubrk_open(type, "en_US", sample, -1, &status);
        Require(status <= 0 && bi != nullptr, "ubrk_open builtin type failed");
        Require(ubrk_first(bi) == 0, "builtin ubrk_first mismatch");
        Require(ubrk_next(bi) > 0, "builtin ubrk_next mismatch");
        ubrk_close(bi);
    }

    std::int32_t status = 0;
    const char16_t customRules[] = u"[a-z]+ {100};";
    const char16_t text[] = u"abc def";
    UBreakIterator* ruleBi = ubrk_openRules_nid_postfix(customRules, -1, text, -1, nullptr, &status);
    Require(status == 0 && ruleBi != nullptr, "ubrk_openRules failed");
    Require(ubrk_first(ruleBi) == 0 && ubrk_next(ruleBi) == 3 && ubrk_getRuleStatus(ruleBi) == 100,
            "custom rule iteration failed");

    status = 0;
    const auto binLen = ubrk_getBinaryRules_nid_postfix(ruleBi, nullptr, 0, &status);
    Require(status == 0 && binLen > 0, "ubrk_getBinaryRules preflight failed");
    std::vector<std::uint8_t> binBuf(static_cast<std::size_t>(binLen));
    status = 0;
    const auto copied = ubrk_getBinaryRules_nid_postfix(ruleBi, binBuf.data(), binLen, &status);
    Require(status == 0 && copied == binLen, "ubrk_getBinaryRules copy failed");

    status = 0;
    UBreakIterator* binBi = ubrk_openBinaryRules_nid_postfix(binBuf.data(), binLen, text, -1, &status);
    Require(status == 0 && binBi != nullptr, "ubrk_openBinaryRules failed");
    Require(ubrk_first(binBi) == 0 && ubrk_next(binBi) == 3 && ubrk_getRuleStatus(binBi) == 100,
            "binary rules iteration failed");
    ubrk_close(binBi);
    ubrk_close(ruleBi);
}

void TestUTextAvailabilityAndTitle() {
    std::int32_t status = 0;
    const char16_t textA[] = u"hello world";
    UText* utA = utext_openUChars(nullptr, textA, -1, &status);
    Require(status == 0 && utA != nullptr, "utext_openUChars A failed");

    UBreakIterator* bi = ubrk_open(1, "en_US", nullptr, 0, &status);
    Require(status <= 0 && bi != nullptr, "ubrk_open for UText failed");
    ubrk_setUText(bi, utA, &status);
    Require(status == 0 && ubrk_first(bi) == 0 && ubrk_next(bi) == 5, "ubrk_setUText failed");

    const char16_t textB[] = u"hello world";
    UText* utB = utext_openUChars(nullptr, textB, -1, &status);
    Require(status == 0 && utB != nullptr, "utext_openUChars B failed");
    ubrk_refreshUText_nid_postfix(bi, utB, &status);
    Require(status == 0 && ubrk_next(bi) == 6 && ubrk_next(bi) == 11, "ubrk_refreshUText failed");

    ubrk_close(bi);
    utext_close(utA);
    utext_close(utB);

    const auto availCount = ubrk_countAvailable();
    Require(availCount >= 0, "ubrk_countAvailable negative");
    if (availCount > 0) {
        Require(ubrk_getAvailable(0) != nullptr, "ubrk_getAvailable(0) null");
    }

    char16_t titled[64]{};
    const char16_t src[] = u"hELLO wORLD from ps5";
    status = 0;
    const auto titledLen = u_strToTitle_nid_postfix(titled, 64, src, -1, nullptr, "en_US", &status);
    Require(status == 0 && titledLen == 20, "u_strToTitle length mismatch");
    const std::u16string expected = u"Hello World From Ps5";
    Require(std::u16string(titled, static_cast<std::size_t>(titledLen)) == expected, "u_strToTitle output mismatch");
}

}

int main() {
    try {
        ApplicationHeapInitialize_nid_no_patch(ApplicationEmptyProcessParameters_nid_no_patch());
        TestWordAndNavigation();
        TestAllBuiltinTypesAndRules();
        TestUTextAvailabilityAndTitle();
        LibcRunShutdown_nid_postfix();
        return 0;
    } catch (const std::exception& error) {
        std::fprintf(stderr, "%s\n", error.what());
        try { LibcRunShutdown_nid_postfix(); }
        catch (...) {}
        return 1;
    }
}
