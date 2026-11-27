#include "prx/libSceIcu/libSceIcu.hpp"
#include "prx/libc/include/ApplicationHeap.hpp"
#include "prx/libc/include/Shutdown.hpp"
#include <array>
#include <cstdint>
#include <cstring>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

void Require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

int g_traceEntries = 0;
int g_traceExits = 0;
int g_traceDataCalls = 0;
std::string g_lastTraceFormatted;

void APS5_VABI OnTraceEntry(const void* context, std::int32_t fnNumber) {
    if (context && fnNumber == 0) ++g_traceEntries;
}

void APS5_VABI OnTraceExit(const void* context, std::int32_t fnNumber, const char* fmt, VaList* args) {
    if (!context || fnNumber != 0) return;
    ++g_traceExits;
    char buf[128]{};
    utrace_vformat_nid_postfix(buf, sizeof(buf), 0, fmt, args);
    g_lastTraceFormatted = buf;
}

void APS5_VABI OnTraceData(const void* context, std::int32_t fnNumber, std::int32_t level, const char* fmt, VaList* args) {
    if (!context || fnNumber != 0 || level != 5) return;
    ++g_traceDataCalls;
    char buf[128]{};
    utrace_vformat_nid_postfix(buf, sizeof(buf), 0, fmt, args);
    g_lastTraceFormatted = buf;
}

void TestTrace() {
    const auto oldLevel = utrace_getLevel_nid_postfix();
    utrace_setLevel_nid_postfix(9);
    Require(utrace_getLevel_nid_postfix() == 9, "utrace level mismatch");
    const char* fnName = utrace_functionName_nid_postfix(0);
    Require(fnName != nullptr && std::strcmp(fnName, "u_init") == 0, "utrace_functionName mismatch");

    int tag = 42;
    utrace_setFunctions_nid_postfix(&tag, OnTraceEntry, OnTraceExit, OnTraceData);
    const void* ctx = nullptr;
    Icu::TraceEntryFn e = nullptr;
    Icu::TraceExitFn x = nullptr;
    Icu::TraceDataFn d = nullptr;
    utrace_getFunctions_nid_postfix(&ctx, &e, &x, &d);
    Require(ctx == &tag && e == OnTraceEntry && x == OnTraceExit && d == OnTraceData, "utrace_getFunctions mismatch");

    utrace_entry_nid_postfix(0);
    Require(g_traceEntries == 1, "utrace_entry did not fire");
    utrace_exit_nid_postfix(0, 1, 0x1234);
    Require(g_traceExits == 1 && g_lastTraceFormatted.find("00001234") != std::string::npos, "utrace_exit mismatch");
    utrace_data_nid_postfix(0, 5, "val=%s %h", "ok", 0xabcd);
    Require(g_traceDataCalls == 1 && g_lastTraceFormatted == "val=ok abcd", "utrace_data mismatch");

    char out[64]{};
    const auto len = utrace_format_nid_postfix(out, sizeof(out), 2, "x=%b", 0x5a);
    Require(len > 0 && std::strcmp(out, "  x=5a") == 0, "utrace_format mismatch");

    utrace_setFunctions_nid_postfix(nullptr, nullptr, nullptr, nullptr);
    utrace_setLevel_nid_postfix(oldLevel);
}

std::uint32_t APS5_VABI IdentityValue(const void*, std::uint32_t v) {
    return v;
}

std::int8_t APS5_VABI CountRange(const void* ctx, std::int32_t start, std::int32_t end, std::uint32_t value) {
    auto* count = static_cast<int*>(const_cast<void*>(ctx));
    if (start <= end && value == 77) ++(*count);
    return 1;
}

void TestTrie2AndSwap() {
    std::int32_t status = 0;
    UTrie2* dummy = utrie2_openDummy_nid_postfix(0, 77, 99, &status);
    Require(status == 0 && dummy != nullptr, "utrie2_openDummy failed");
    Require(utrie2_isFrozen_nid_postfix(dummy) != 0, "dummy trie not frozen");
    Require(utrie2_get32_nid_postfix(dummy, 'A') == 77, "utrie2_get32 mismatch");
    Require(utrie2_get32FromLeadSurrogateCodeUnit_nid_postfix(dummy, 0xd800) == 77, "utrie2 lead surrogate mismatch");

    int ranges = 0;
    utrie2_enum_nid_postfix(dummy, IdentityValue, CountRange, &ranges);
    Require(ranges > 0, "utrie2_enum found no ranges");

    int leadRanges = 0;
    utrie2_enumForLeadSurrogate_nid_postfix(dummy, 0xd800, IdentityValue, CountRange, &leadRanges);
    Require(leadRanges > 0, "utrie2_enumForLeadSurrogate found no ranges");

    const std::int32_t needed = utrie2_serialize_nid_postfix(dummy, nullptr, 0, &status);
    Require(needed > 0 && status == 15, "utrie2_serialize preflight failed");
    status = 0;
    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(needed) + 16);
    const std::int32_t written = utrie2_serialize_nid_postfix(dummy, bytes.data(), needed, &status);
    Require(status == 0 && written == needed, "utrie2_serialize failed");

    std::int32_t actual = 0;
    UTrie2* reopened = utrie2_openFromSerialized_nid_postfix(0, bytes.data(), written, &actual, &status);
    Require(status == 0 && reopened != nullptr && actual == written, "utrie2_openFromSerialized failed");
    Require(utrie2_get32_nid_postfix(reopened, 'Z') == 77, "reopened trie value mismatch");

    const std::uint8_t utf8[] = {0xc3, 0xa9};
    const auto nextIdx = utrie2_internalU8NextIndex_nid_postfix(reopened, utf8[0], utf8 + 1, utf8 + 2);
    Require((nextIdx & 7) == 1, "utrie2_internalU8NextIndex mismatch");
    const auto prevIdx = utrie2_internalU8PrevIndex_nid_postfix(reopened, utf8[1], utf8, utf8 + 1);
    Require((prevIdx & 7) == 1, "utrie2_internalU8PrevIndex mismatch");

    UDataSwapper* swapper = udata_openSwapper_nid_postfix(0, 0, 0, 0, &status);
    Require(status == 0 && swapper != nullptr, "udata_openSwapper failed");
    Require(udata_readInt16_nid_postfix(swapper, 0x1234) == 0x1234, "udata_readInt16 direct failed");
    Require(udata_readInt32_nid_postfix(swapper, 0x12345678) == 0x12345678, "udata_readInt32 direct failed");

    std::vector<std::uint8_t> swapped(static_cast<std::size_t>(written));
    const auto swappedLen = utrie2_swap_nid_postfix(swapper, bytes.data(), written, swapped.data(), &status);
    Require(status == 0 && swappedLen == written, "utrie2_swap failed");

    const char ascii[] = "ABC\0";
    char invOut[4]{};
    const auto invLen = udata_swapInvStringBlock_nid_postfix(swapper, ascii, 4, invOut, &status);
    Require(status == 0 && invLen == 4 && std::strcmp(invOut, "ABC") == 0, "udata_swapInvStringBlock failed");
    udata_closeSwapper_nid_postfix(swapper);

    UDataSwapper* beSwapper = udata_openSwapper_nid_postfix(1, 0, 0, 0, &status);
    Require(status == 0 && beSwapper != nullptr, "udata_openSwapper BE failed");
    Require(udata_readInt16_nid_postfix(beSwapper, 0x1234) == 0x3412, "udata_readInt16 swapped failed");
    Require(udata_readInt32_nid_postfix(beSwapper, 0x12345678) == 0x78563412, "udata_readInt32 swapped failed");
    udata_closeSwapper_nid_postfix(beSwapper);

    utrie2_close_nid_postfix(reopened);
    utrie2_close_nid_postfix(dummy);
}

std::int8_t APS5_VABI CountCharName(void* ctx, std::int32_t, std::int32_t, const char*, std::int32_t) {
    auto* count = static_cast<int*>(ctx);
    ++(*count);
    return 1;
}

void APS5_VABI AddCharCount(USet* set, std::int32_t) {
    ++(*reinterpret_cast<int*>(set));
}

void APS5_VABI AddRangeCount(USet* set, std::int32_t start, std::int32_t end) {
    *reinterpret_cast<int*>(set) += (end - start + 1);
}

void TestCharNames() {
    std::int32_t status = 0;
    char name[128]{};
    const auto len = u_charName_nid_postfix('A', 0, name, sizeof(name), &status);
    Require(status == 0 && len > 0 && std::strcmp(name, "LATIN CAPITAL LETTER A") == 0, "u_charName mismatch");

    const auto cp = u_charFromName_nid_postfix(0, "LATIN CAPITAL LETTER A", &status);
    Require(status == 0 && cp == 'A', "u_charFromName mismatch");

    int enumCount = 0;
    u_enumCharNames_nid_postfix('A', 'D', CountCharName, &enumCount, 0, &status);
    Require(status == 0 && enumCount == 3, "u_enumCharNames mismatch");

    Require(uprv_getMaxCharNameLength_nid_postfix() > 20, "uprv_getMaxCharNameLength mismatch");

    int addedChars = 0;
    Icu::GuestSetAdder adder{reinterpret_cast<USet*>(&addedChars), AddCharCount, AddRangeCount, nullptr, nullptr, nullptr};
    uprv_getCharNameCharacters_nid_postfix(&adder);
    Require(addedChars >= 26, "uprv_getCharNameCharacters mismatch");
}

void TestEnumeration() {
    const char* items[] = {"alpha", "beta"};
    std::int32_t status = 0;
    UEnumeration* en = uenum_openCharStringsEnumeration_nid_postfix(items, 2, &status);
    Require(status == 0 && en != nullptr, "uenum_openCharStringsEnumeration failed");
    Require(uenum_count_nid_postfix(en, &status) == 2 && status == 0, "uenum_count mismatch");
    std::int32_t len = 0;
    const char* first = uenum_next_nid_postfix(en, &len, &status);
    Require(status == 0 && first && std::strcmp(first, "alpha") == 0 && len == 5, "uenum_next first mismatch");
    uenum_reset_nid_postfix(en, &status);
    Require(status == 0, "uenum_reset failed");
    const char* again = uenum_next_nid_postfix(en, &len, &status);
    Require(status == 0 && again && std::strcmp(again, "alpha") == 0, "uenum_next after reset mismatch");
    uenum_close_nid_postfix(en);

    const char16_t u1[] = u"hi";
    const char16_t* uitems[] = {u1};
    UEnumeration* uen = uenum_openUCharStringsEnumeration_nid_postfix(uitems, 1, &status);
    Require(status == 0 && uen != nullptr, "uenum_openUCharStringsEnumeration failed");
    const char* narrowed = uenum_nextDefault_nid_postfix(uen, &len, &status);
    Require(status == 0 && narrowed && std::strcmp(narrowed, "hi") == 0 && len == 2, "uenum_nextDefault mismatch");
    uenum_close_nid_postfix(uen);
}

std::int32_t APS5_VABI CompareInt32(const void*, const void* left, const void* right) {
    const auto a = *static_cast<const std::int32_t*>(left);
    const auto b = *static_cast<const std::int32_t*>(right);
    return (a > b) - (a < b);
}

void TestUprvHelpers() {
    Require(uprv_compareASCIIPropertyNames_nid_postfix("White_Space", "whitespace") == 0, "compareASCIIPropertyNames mismatch");
    char16_t buf[16]{};
    const auto digits = uprv_itou_nid_postfix(buf, 16, 255, 16, 4);
    Require(digits == 4 && buf[0] == u'0' && buf[1] == u'0' && buf[2] == u'F' && buf[3] == u'F', "uprv_itou mismatch");
    Require(uprv_pathIsAbsolute_nid_postfix("/app0/data") != 0, "uprv_pathIsAbsolute absolute mismatch");
    Require(uprv_pathIsAbsolute_nid_postfix("relative/path") == 0, "uprv_pathIsAbsolute relative mismatch");

    std::array<std::int32_t, 5> values{50, 10, 40, 20, 30};
    std::int32_t status = 0;
    uprv_sortArray_nid_postfix(values.data(), 5, sizeof(std::int32_t), CompareInt32, nullptr, 1, &status);
    Require(status == 0 && values[0] == 10 && values[4] == 50, "uprv_sortArray mismatch");

    std::int32_t key = 30;
    const auto idx = uprv_stableBinarySearch_nid_postfix(reinterpret_cast<char*>(values.data()), 5, &key, sizeof(std::int32_t), CompareInt32, nullptr);
    Require(idx == 2, "uprv_stableBinarySearch mismatch");

    uprv_tzset_nid_postfix();
    static_cast<void>(uprv_timezone_nid_postfix());
    Require(uprv_tzname_nid_postfix(0) != nullptr, "uprv_tzname mismatch");
}

}

int main() {
    try {
        ApplicationHeapInitialize_nid_no_patch(ApplicationEmptyProcessParameters_nid_no_patch());
        TestTrace();
        TestTrie2AndSwap();
        TestCharNames();
        TestEnumeration();
        TestUprvHelpers();
        LibcRunShutdown_nid_postfix();
        return 0;
    } catch (const std::exception& error) {
        std::fprintf(stderr, "%s\n", error.what());
        try { LibcRunShutdown_nid_postfix(); }
        catch (...) {}
        return 1;
    }
}
