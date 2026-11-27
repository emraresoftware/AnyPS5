#include "prx/libSceIcu/libSceIcu.hpp"
#include "prx/libc/include/ApplicationHeap.hpp"
#include "prx/libc/include/Shutdown.hpp"
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <stdexcept>

namespace {

void Require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

void TestUtf8AndUChars() {
    std::int32_t status = 0;
    const char utf8[] = "A\xc3\xa9Z";
    UText* ut = utext_openUTF8_nid_postfix(nullptr, utf8, -1, &status);
    Require(status == 0 && ut != nullptr, "utext_openUTF8 failed");
    Require(utext_nativeLength_nid_postfix(ut) == 4, "utext_nativeLength mismatch");
    Require(utext_isLengthExpensive_nid_postfix(ut) == 0, "utext_isLengthExpensive mismatch");
    Require(utext_isWritable_nid_postfix(ut) == 0, "utext_isWritable mismatch");
    Require(utext_hasMetaData_nid_postfix(ut) == 0, "utext_hasMetaData mismatch");

    Require(utext_current32_nid_postfix(ut) == 'A', "utext_current32 A mismatch");
    Require(utext_next32_nid_postfix(ut) == 'A', "utext_next32 A mismatch");
    Require(utext_getNativeIndex_nid_postfix(ut) == 1, "utext_getNativeIndex mismatch");
    Require(utext_next32_nid_postfix(ut) == 0x00e9, "utext_next32 e-acute mismatch");
    Require(utext_getNativeIndex_nid_postfix(ut) == 3, "utext_getNativeIndex after utf8 mismatch");
    Require(utext_previous32_nid_postfix(ut) == 0x00e9, "utext_previous32 mismatch");
    Require(utext_char32At_nid_postfix(ut, 3) == 'Z', "utext_char32At Z mismatch");
    Require(utext_next32From_nid_postfix(ut, 1) == 0x00e9, "utext_next32From mismatch");
    Require(utext_previous32From_nid_postfix(ut, 4) == 'Z', "utext_previous32From mismatch");
    utext_setNativeIndex_nid_postfix(ut, 0);
    Require(utext_moveIndex32_nid_postfix(ut, 2) != 0 && utext_getNativeIndex_nid_postfix(ut) == 3, "utext_moveIndex32 mismatch");
    Require(utext_getPreviousNativeIndex_nid_postfix(ut) == 1, "utext_getPreviousNativeIndex mismatch");

    char16_t extracted[8]{};
    const auto extLen = utext_extract_nid_postfix(ut, 0, 4, extracted, 8, &status);
    Require(status == 0 && extLen == 3 && extracted[0] == u'A' && extracted[1] == 0x00e9 && extracted[2] == u'Z',
            "utext_extract mismatch");

    UText* cloned = utext_clone_nid_postfix(nullptr, ut, 0, 1, &status);
    Require(status == 0 && cloned != nullptr, "utext_clone failed");
    Require(utext_equals_nid_postfix(ut, cloned) != 0, "utext_equals mismatch");
    utext_freeze_nid_postfix(cloned);
    utext_close(cloned);
    utext_close(ut);

    const char16_t u16[] = u"PS5";
    UText* ut16 = utext_openUChars(nullptr, u16, 3, &status);
    Require(status == 0 && ut16 != nullptr && utext_nativeLength_nid_postfix(ut16) == 3, "utext_openUChars failed");
    Require(utext_next32_nid_postfix(ut16) == 'P' && utext_next32_nid_postfix(ut16) == 'S', "ut16 next32 mismatch");
    utext_close(ut16);

    UText* raw = utext_setup(nullptr, 16, &status);
    Require(status == 0 && raw != nullptr, "utext_setup failed");
    alignas(8) std::uint8_t emptyFuncs[96]{};
    const void* funcsPtr = emptyFuncs;
    std::memcpy(reinterpret_cast<std::uint8_t*>(raw) + 56, &funcsPtr, sizeof(funcsPtr));
    UText* reused = utext_openUChars(raw, u16, 3, &status);
    Require(status == 0 && reused == raw && utext_next32_nid_postfix(reused) == 'P', "utext_setup reuse failed");

    std::int32_t writeStatus = 0;
    const char16_t rep[] = u"X";
    utext_replace_nid_postfix(reused, 0, 1, rep, 1, &writeStatus);
    Require(writeStatus != 0, "utext_replace on read-only text should fail");
    writeStatus = 0;
    utext_copy_nid_postfix(reused, 0, 1, 2, 0, &writeStatus);
    Require(writeStatus != 0, "utext_copy on read-only text should fail");
    utext_close(reused);
}

}

int main() {
    try {
        ApplicationHeapInitialize_nid_no_patch(ApplicationEmptyProcessParameters_nid_no_patch());
        TestUtf8AndUChars();
        LibcRunShutdown_nid_postfix();
        return 0;
    } catch (const std::exception& error) {
        std::fprintf(stderr, "%s\n", error.what());
        try { LibcRunShutdown_nid_postfix(); }
        catch (...) {}
        return 1;
    }
}
