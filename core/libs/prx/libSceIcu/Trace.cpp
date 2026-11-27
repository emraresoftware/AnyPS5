#include "prx/libSceIcu/Trace.hpp"
#include "unicode/utrace.h"
#include "utracimp.h"
#include <cstdarg>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <mutex>

#ifdef _WIN32
#define APS5_TRACE_VA_LIST __builtin_sysv_va_list
#define APS5_TRACE_VA_START(list, last) __builtin_sysv_va_start(list, last)
#define APS5_TRACE_VA_END(list) __builtin_sysv_va_end(list)
#else
#define APS5_TRACE_VA_LIST std::va_list
#define APS5_TRACE_VA_START(list, last) va_start(list, last)
#define APS5_TRACE_VA_END(list) va_end(list)
#endif

namespace {

std::mutex g_traceMutex;
const void* g_guestContext = nullptr;
Icu::TraceEntryFn g_guestEntry = nullptr;
Icu::TraceExitFn g_guestExit = nullptr;
Icu::TraceDataFn g_guestData = nullptr;

void U_CALLCONV HostTraceEntry(const void*, std::int32_t fnNumber) {
    Icu::TraceEntryFn fn = nullptr;
    const void* ctx = nullptr;
    {
        std::lock_guard lock(g_traceMutex);
        fn = g_guestEntry;
        ctx = g_guestContext;
    }
    if (fn) fn(ctx, fnNumber);
}

void U_CALLCONV HostTraceExit(const void*, std::int32_t fnNumber, const char* fmt, va_list args) {
    Icu::TraceExitFn fn = nullptr;
    const void* ctx = nullptr;
    {
        std::lock_guard lock(g_traceMutex);
        fn = g_guestExit;
        ctx = g_guestContext;
    }
    if (!fn) return;
#ifdef _WIN32
    VaList list{48, 176, args, nullptr};
    fn(ctx, fnNumber, fmt, &list);
#else
    fn(ctx, fnNumber, fmt, reinterpret_cast<VaList*>(args));
#endif
}

void U_CALLCONV HostTraceData(const void*, std::int32_t fnNumber, std::int32_t level, const char* fmt, va_list args) {
    Icu::TraceDataFn fn = nullptr;
    const void* ctx = nullptr;
    {
        std::lock_guard lock(g_traceMutex);
        fn = g_guestData;
        ctx = g_guestContext;
    }
    if (!fn) return;
#ifdef _WIN32
    VaList list{48, 176, args, nullptr};
    fn(ctx, fnNumber, level, fmt, &list);
#else
    fn(ctx, fnNumber, level, fmt, reinterpret_cast<VaList*>(args));
#endif
}

const char* ExitFormatForType(std::int32_t returnType) {
    switch (returnType) {
    case 0:
        return "Returns.";
    case UTRACE_EXITV_I32:
        return "Returns %d.";
    case UTRACE_EXITV_STATUS:
        return "Returns.  Status = %d.";
    case UTRACE_EXITV_I32 | UTRACE_EXITV_STATUS:
        return "Returns %d.  Status = %d.";
    case UTRACE_EXITV_PTR | UTRACE_EXITV_STATUS:
        return "Returns %d.  Status = %p.";
    default:
        return nullptr;
    }
}

#ifdef _WIN32
void OutputChar(char c, char* outBuf, std::int32_t* outIx, std::int32_t capacity, std::int32_t indent) {
    if (*outIx == 0 ||
        (c != '\n' && c != 0 && *outIx < capacity && outBuf[(*outIx) - 1] == '\n') ||
        (c == '\n' && *outIx >= capacity)) {
        for (std::int32_t i = 0; i < indent; ++i) {
            if (*outIx < capacity) outBuf[*outIx] = ' ';
            (*outIx)++;
        }
    }
    if (*outIx < capacity) outBuf[*outIx] = c;
    if (c != 0) (*outIx)++;
}

void OutputHexBytes(std::int64_t val, std::int32_t chars, char* outBuf, std::int32_t* outIx, std::int32_t capacity) {
    static constexpr char Hex[] = "0123456789abcdef";
    for (std::int32_t shift = (chars - 1) * 4; shift >= 0; shift -= 4) {
        OutputChar(Hex[(val >> shift) & 0xf], outBuf, outIx, capacity, 0);
    }
}

void OutputPtrBytes(void* val, char* outBuf, std::int32_t* outIx, std::int32_t capacity) {
    const auto* bytes = reinterpret_cast<const unsigned char*>(&val);
    for (std::size_t i = sizeof(void*); i > 0; --i) {
        OutputHexBytes(bytes[i - 1], 2, outBuf, outIx, capacity);
    }
}

void OutputString(const char* s, char* outBuf, std::int32_t* outIx, std::int32_t capacity, std::int32_t indent) {
    if (!s) s = "*NULL*";
    std::int32_t i = 0;
    char c;
    do {
        c = s[i++];
        OutputChar(c, outBuf, outIx, capacity, indent);
    } while (c != 0);
}

void OutputUString(const char16_t* s, std::int32_t len, char* outBuf, std::int32_t* outIx, std::int32_t capacity, std::int32_t indent) {
    if (!s) {
        OutputString(nullptr, outBuf, outIx, capacity, indent);
        return;
    }
    for (std::int32_t i = 0; i < len || len == -1; ++i) {
        const char16_t c = s[i];
        OutputHexBytes(c, 4, outBuf, outIx, capacity);
        OutputChar(' ', outBuf, outIx, capacity, indent);
        if (len == -1 && c == 0) break;
    }
}

std::uint64_t NextGpArg(VaList& list) {
    std::uint64_t value = 0;
    if (list.gp_offset < 48) {
        std::memcpy(&value, static_cast<const char*>(list.reg_save_area) + list.gp_offset, sizeof(value));
        list.gp_offset += 8;
    } else {
        std::memcpy(&value, list.overflow_arg_area, sizeof(value));
        list.overflow_arg_area = static_cast<char*>(list.overflow_arg_area) + 8;
    }
    return value;
}

std::int32_t FormatSysV(char* outBuf, std::int32_t capacity, std::int32_t indent, const char* fmt, VaList* args) {
    VaList list{};
    if (args) std::memcpy(&list, args, sizeof(list));
    std::int32_t outIx = 0;
    std::int32_t fmtIx = 0;
    for (;;) {
        char fmtC = fmt[fmtIx++];
        if (fmtC != '%') {
            OutputChar(fmtC, outBuf, &outIx, capacity, indent);
            if (fmtC == 0) break;
            continue;
        }
        fmtC = fmt[fmtIx++];
        switch (fmtC) {
        case 'c':
            OutputChar(static_cast<char>(NextGpArg(list)), outBuf, &outIx, capacity, indent);
            break;
        case 's':
            OutputString(reinterpret_cast<const char*>(NextGpArg(list)), outBuf, &outIx, capacity, indent);
            break;
        case 'S': {
            const auto* ptr = reinterpret_cast<const char16_t*>(NextGpArg(list));
            const auto len = static_cast<std::int32_t>(NextGpArg(list));
            OutputUString(ptr, len, outBuf, &outIx, capacity, indent);
            break;
        }
        case 'b':
            OutputHexBytes(static_cast<std::int32_t>(NextGpArg(list)), 2, outBuf, &outIx, capacity);
            break;
        case 'h':
            OutputHexBytes(static_cast<std::int32_t>(NextGpArg(list)), 4, outBuf, &outIx, capacity);
            break;
        case 'd':
            OutputHexBytes(static_cast<std::int32_t>(NextGpArg(list)), 8, outBuf, &outIx, capacity);
            break;
        case 'l':
            OutputHexBytes(static_cast<std::int64_t>(NextGpArg(list)), 16, outBuf, &outIx, capacity);
            break;
        case 'p':
            OutputPtrBytes(reinterpret_cast<void*>(NextGpArg(list)), outBuf, &outIx, capacity);
            break;
        case 0:
            OutputChar('%', outBuf, &outIx, capacity, indent);
            --fmtIx;
            break;
        case 'v': {
            const char vecType = fmt[fmtIx];
            if (vecType != 0) ++fmtIx;
            auto* raw = reinterpret_cast<void*>(NextGpArg(list));
            const auto vecLen = static_cast<std::int32_t>(NextGpArg(list));
            if (!raw) {
                OutputString("*NULL* ", outBuf, &outIx, capacity, indent);
            } else {
                const auto* i8 = static_cast<const char*>(raw);
                const auto* i16 = static_cast<const std::int16_t*>(raw);
                const auto* i32 = static_cast<const std::int32_t*>(raw);
                const auto* i64 = static_cast<const std::int64_t*>(raw);
                auto* const* ptrs = static_cast<void* const*>(raw);
                for (std::int32_t i = 0; i < vecLen || vecLen == -1; ++i) {
                    std::int64_t val = 0;
                    std::int32_t chars = 0;
                    switch (vecType) {
                    case 'b': chars = 2; val = *i8++; break;
                    case 'h': chars = 4; val = *i16++; break;
                    case 'd': chars = 8; val = *i32++; break;
                    case 'l': chars = 16; val = *i64++; break;
                    case 'p': chars = 0; OutputPtrBytes(*ptrs++, outBuf, &outIx, capacity); break;
                    case 'c': chars = 0; OutputChar(*i8++, outBuf, &outIx, capacity, indent); break;
                    case 's': chars = 0; OutputString(*reinterpret_cast<const char* const*>(ptrs++), outBuf, &outIx, capacity, indent); break;
                    case 'S': chars = 0; OutputUString(*reinterpret_cast<const char16_t* const*>(ptrs++), -1, outBuf, &outIx, capacity, indent); break;
                    default: break;
                    }
                    if (chars > 0) OutputHexBytes(val, chars, outBuf, &outIx, capacity);
                    OutputChar(' ', outBuf, &outIx, capacity, indent);
                    if (vecLen == -1 && val == 0) break;
                }
            }
            break;
        }
        default:
            OutputChar(fmtC, outBuf, &outIx, capacity, indent);
            break;
        }
    }
    OutputChar(0, outBuf, &outIx, capacity, indent);
    return outIx + 1;
}
#endif

}

extern "C" {

void APS5_VABI utrace_setLevel_nid_postfix(std::int32_t traceLevel) {
    utrace_setLevel(traceLevel);
}

std::int32_t APS5_VABI utrace_getLevel_nid_postfix() {
    return utrace_getLevel();
}

const char* APS5_VABI utrace_functionName_nid_postfix(std::int32_t fnNumber) {
    return utrace_functionName(fnNumber);
}

void APS5_VABI utrace_setFunctions_nid_postfix(const void* context, Icu::TraceEntryFn entry, Icu::TraceExitFn exit,
                                               Icu::TraceDataFn data) {
    {
        std::lock_guard lock(g_traceMutex);
        g_guestContext = context;
        g_guestEntry = entry;
        g_guestExit = exit;
        g_guestData = data;
    }
    utrace_setFunctions(context, entry ? HostTraceEntry : nullptr, exit ? HostTraceExit : nullptr,
                        data ? HostTraceData : nullptr);
}

void APS5_VABI utrace_getFunctions_nid_postfix(const void** context, Icu::TraceEntryFn* entry, Icu::TraceExitFn* exit,
                                               Icu::TraceDataFn* data) {
    std::lock_guard lock(g_traceMutex);
    if (context) *context = g_guestContext;
    if (entry) *entry = g_guestEntry;
    if (exit) *exit = g_guestExit;
    if (data) *data = g_guestData;
}

void APS5_VABI utrace_entry_nid_postfix(std::int32_t fnNumber) {
    HostTraceEntry(nullptr, fnNumber);
}

void APS5_VABI utrace_exit_nid_postfix(std::int32_t fnNumber, std::int32_t returnType, ...) {
    Icu::TraceExitFn fn = nullptr;
    const void* ctx = nullptr;
    {
        std::lock_guard lock(g_traceMutex);
        fn = g_guestExit;
        ctx = g_guestContext;
    }
    if (!fn) return;
    const char* fmt = ExitFormatForType(returnType);
    if (!fmt) return;
    APS5_TRACE_VA_LIST args;
    APS5_TRACE_VA_START(args, returnType);
    fn(ctx, fnNumber, fmt, reinterpret_cast<VaList*>(args));
    APS5_TRACE_VA_END(args);
}

void APS5_VABI utrace_data_nid_postfix(std::int32_t fnNumber, std::int32_t level, const char* fmt, ...) {
    Icu::TraceDataFn fn = nullptr;
    const void* ctx = nullptr;
    {
        std::lock_guard lock(g_traceMutex);
        fn = g_guestData;
        ctx = g_guestContext;
    }
    if (!fn) return;
    APS5_TRACE_VA_LIST args;
    APS5_TRACE_VA_START(args, fmt);
    fn(ctx, fnNumber, level, fmt, reinterpret_cast<VaList*>(args));
    APS5_TRACE_VA_END(args);
}

std::int32_t APS5_VABI utrace_vformat_nid_postfix(char* outBuf, std::int32_t capacity, std::int32_t indent,
                                                  const char* fmt, VaList* args) {
#ifdef _WIN32
    return FormatSysV(outBuf, capacity, indent, fmt, args);
#else
    std::va_list copy;
    va_copy(copy, *reinterpret_cast<std::va_list*>(args));
    const auto result = utrace_vformat(outBuf, capacity, indent, fmt, copy);
    va_end(copy);
    return result;
#endif
}

std::int32_t APS5_VABI utrace_format_nid_postfix(char* outBuf, std::int32_t capacity, std::int32_t indent,
                                                 const char* fmt, ...) {
    APS5_TRACE_VA_LIST args;
    APS5_TRACE_VA_START(args, fmt);
    const auto result = utrace_vformat_nid_postfix(outBuf, capacity, indent, fmt, reinterpret_cast<VaList*>(args));
    APS5_TRACE_VA_END(args);
    return result;
}

}
