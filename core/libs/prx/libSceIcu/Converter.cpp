#include "prx/libc/include/General.hpp"
#include "prx/libSceIcu/ConverterCallbacks.hpp"
#include "ucnv_bld.h"
#include "ucnv_imp.h"
#include "ucnv_io.h"
#include "unicode/ucnv.h"
#include "unicode/ucnv_cb.h"
#include "unicode/ucnv_err.h"
#include <cstdint>
#include <memory>
#include <mutex>
#include <unordered_map>

namespace {

constexpr auto HostOpen = &ucnv_open;
constexpr auto HostOpenU = &ucnv_openU;
constexpr auto HostOpenCCSID = &ucnv_openCCSID;
constexpr auto HostClose = &ucnv_close;
constexpr auto HostReset = &ucnv_reset;
constexpr auto HostResetFromUnicode = &ucnv_resetFromUnicode;
constexpr auto HostResetToUnicode = &ucnv_resetToUnicode;
constexpr auto HostGetName = &ucnv_getName;
constexpr auto HostGetType = &ucnv_getType;
constexpr auto HostGetPlatform = &ucnv_getPlatform;
constexpr auto HostGetCCSID = &ucnv_getCCSID;
constexpr auto HostGetMaxCharSize = &ucnv_getMaxCharSize;
constexpr auto HostGetMinCharSize = &ucnv_getMinCharSize;
constexpr auto HostIsAmbiguous = &ucnv_isAmbiguous;
constexpr auto HostIsFixedWidth = &ucnv_isFixedWidth;
constexpr auto HostUsesFallback = &ucnv_usesFallback;
constexpr auto HostSetFallback = &ucnv_setFallback;
constexpr auto HostGetSubstChars = &ucnv_getSubstChars;
constexpr auto HostSetSubstChars = &ucnv_setSubstChars;
constexpr auto HostSetSubstString = &ucnv_setSubstString;
constexpr auto HostGetInvalidChars = &ucnv_getInvalidChars;
constexpr auto HostGetInvalidUChars = &ucnv_getInvalidUChars;
constexpr auto HostGetStarters = &ucnv_getStarters;
constexpr auto HostFromUCountPending = &ucnv_fromUCountPending;
constexpr auto HostToUCountPending = &ucnv_toUCountPending;
constexpr auto HostFromUnicode = &ucnv_fromUnicode;
constexpr auto HostToUnicode = &ucnv_toUnicode;
constexpr auto HostFromUChars = &ucnv_fromUChars;
constexpr auto HostToUChars = &ucnv_toUChars;
constexpr auto HostConvert = &ucnv_convert;
constexpr auto HostConvertEx = &ucnv_convertEx;
constexpr auto HostGetNextUChar = &ucnv_getNextUChar;
constexpr auto HostFromAlgorithmic = &ucnv_fromAlgorithmic;
constexpr auto HostToAlgorithmic = &ucnv_toAlgorithmic;
constexpr auto HostSafeClone = &ucnv_safeClone;
constexpr auto HostFlushCache = &ucnv_flushCache;
constexpr auto HostEnableCleanup = &ucnv_enableCleanup;
constexpr auto HostSetFromUCallBack = &ucnv_setFromUCallBack;
constexpr auto HostSetToUCallBack = &ucnv_setToUCallBack;
constexpr auto HostGetFromUCallBack = &ucnv_getFromUCallBack;
constexpr auto HostGetToUCallBack = &ucnv_getToUCallBack;
constexpr auto HostCbFromUWriteBytes = &ucnv_cbFromUWriteBytes;
constexpr auto HostCbFromUWriteUChars = &ucnv_cbFromUWriteUChars;
constexpr auto HostCbToUWriteUChars = &ucnv_cbToUWriteUChars;
constexpr auto HostCbToUWriteSub = &ucnv_cbToUWriteSub;
constexpr auto HostIoCountKnownConverters = &ucnv_io_countKnownConverters;
constexpr auto HostIoGetConverterName = &ucnv_io_getConverterName;
constexpr auto HostCreateConverter = &ucnv_createConverter;
constexpr auto HostLoad = &ucnv_load;
constexpr auto HostUnload = &ucnv_unload;

constexpr auto HostFromStop = &UCNV_FROM_U_CALLBACK_STOP;
constexpr auto HostFromSkip = &UCNV_FROM_U_CALLBACK_SKIP;
constexpr auto HostFromSub = &UCNV_FROM_U_CALLBACK_SUBSTITUTE;
constexpr auto HostFromEsc = &UCNV_FROM_U_CALLBACK_ESCAPE;
constexpr auto HostToStop = &UCNV_TO_U_CALLBACK_STOP;
constexpr auto HostToSkip = &UCNV_TO_U_CALLBACK_SKIP;
constexpr auto HostToSub = &UCNV_TO_U_CALLBACK_SUBSTITUTE;
constexpr auto HostToEsc = &UCNV_TO_U_CALLBACK_ESCAPE;

using GuestFromU = void (APS5_VABI*)(const void*, Icu::ConverterFromUnicodeArgs*, const char16_t*, std::int32_t,
                                     std::int32_t, std::int32_t, std::int32_t*);
using GuestToU = void (APS5_VABI*)(const void*, Icu::ConverterToUnicodeArgs*, const char*, std::int32_t, std::int32_t,
                                   std::int32_t*);

struct FromUSlot {
    GuestFromU action = nullptr;
    const void* context = nullptr;
};

struct ToUSlot {
    GuestToU action = nullptr;
    const void* context = nullptr;
};

std::mutex g_cbMutex;
std::unordered_map<const UConverter*, std::shared_ptr<FromUSlot>> g_fromCallbacks;
std::unordered_map<const UConverter*, std::shared_ptr<ToUSlot>> g_toCallbacks;

void U_CALLCONV ForwardFromU(const void* context, UConverterFromUnicodeArgs* args, const UChar* codeUnits,
                             std::int32_t length, UChar32 codePoint, UConverterCallbackReason reason, UErrorCode* err) {
    const auto* slot = static_cast<const FromUSlot*>(context);
    if (!slot || !slot->action) return;
    slot->action(slot->context, reinterpret_cast<Icu::ConverterFromUnicodeArgs*>(args), codeUnits, length, codePoint,
                 static_cast<std::int32_t>(reason), reinterpret_cast<std::int32_t*>(err));
}

void U_CALLCONV ForwardToU(const void* context, UConverterToUnicodeArgs* args, const char* codeUnits,
                           std::int32_t length, UConverterCallbackReason reason, UErrorCode* err) {
    const auto* slot = static_cast<const ToUSlot*>(context);
    if (!slot || !slot->action) return;
    slot->action(slot->context, reinterpret_cast<Icu::ConverterToUnicodeArgs*>(args), codeUnits, length,
                 static_cast<std::int32_t>(reason), reinterpret_cast<std::int32_t*>(err));
}

GuestFromU HostToGuestFromU(UConverterFromUCallback action, const void* hostContext, const void** guestContext) {
    if (action == ForwardFromU && hostContext) {
        const auto* slot = static_cast<const FromUSlot*>(hostContext);
        if (guestContext) *guestContext = slot->context;
        return slot->action;
    }
    if (guestContext) *guestContext = hostContext;
    if (action == HostFromStop) return UCNV_FROM_U_CALLBACK_STOP_nid_postfix;
    if (action == HostFromSkip) return UCNV_FROM_U_CALLBACK_SKIP_nid_postfix;
    if (action == HostFromSub) return UCNV_FROM_U_CALLBACK_SUBSTITUTE_nid_postfix;
    if (action == HostFromEsc) return UCNV_FROM_U_CALLBACK_ESCAPE_nid_postfix;
    return nullptr;
}

GuestToU HostToGuestToU(UConverterToUCallback action, const void* hostContext, const void** guestContext) {
    if (action == ForwardToU && hostContext) {
        const auto* slot = static_cast<const ToUSlot*>(hostContext);
        if (guestContext) *guestContext = slot->context;
        return slot->action;
    }
    if (guestContext) *guestContext = hostContext;
    if (action == HostToStop) return UCNV_TO_U_CALLBACK_STOP_nid_postfix;
    if (action == HostToSkip) return UCNV_TO_U_CALLBACK_SKIP_nid_postfix;
    if (action == HostToSub) return UCNV_TO_U_CALLBACK_SUBSTITUTE_nid_postfix;
    if (action == HostToEsc) return UCNV_TO_U_CALLBACK_ESCAPE_nid_postfix;
    return nullptr;
}

UConverterFromUCallback BuiltinFromU(GuestFromU action) {
    if (action == UCNV_FROM_U_CALLBACK_STOP_nid_postfix) return HostFromStop;
    if (action == UCNV_FROM_U_CALLBACK_SKIP_nid_postfix) return HostFromSkip;
    if (action == UCNV_FROM_U_CALLBACK_SUBSTITUTE_nid_postfix) return HostFromSub;
    if (action == UCNV_FROM_U_CALLBACK_ESCAPE_nid_postfix) return HostFromEsc;
    return nullptr;
}

UConverterToUCallback BuiltinToU(GuestToU action) {
    if (action == UCNV_TO_U_CALLBACK_STOP_nid_postfix) return HostToStop;
    if (action == UCNV_TO_U_CALLBACK_SKIP_nid_postfix) return HostToSkip;
    if (action == UCNV_TO_U_CALLBACK_SUBSTITUTE_nid_postfix) return HostToSub;
    if (action == UCNV_TO_U_CALLBACK_ESCAPE_nid_postfix) return HostToEsc;
    return nullptr;
}

}

#undef ucnv_open
#undef ucnv_close
#undef ucnv_reset
#undef ucnv_getName
#undef ucnv_setFallback
#undef ucnv_setSubstChars
#undef ucnv_setFromUCallBack
#undef ucnv_setToUCallBack
#undef ucnv_fromUnicode
#undef ucnv_toUnicode
#undef ucnv_toUChars
#undef ucnv_convertEx
#undef ucnv_cbFromUWriteBytes

#include "prx/libSceIcu/Converter.hpp"

extern "C" {

UConverter* APS5_VABI ucnv_open(const char* converterName, std::int32_t* err) {
    if (!err) APS5_INVALID_ARG_EX;
    return HostOpen(converterName, reinterpret_cast<UErrorCode*>(err));
}

void APS5_VABI ucnv_close(UConverter* converter) {
    if (!converter) return;
    HostClose(converter);
    std::lock_guard lock(g_cbMutex);
    g_fromCallbacks.erase(converter);
    g_toCallbacks.erase(converter);
}

void APS5_VABI ucnv_reset(UConverter* converter) {
    HostReset(converter);
}

const char* APS5_VABI ucnv_getName(const UConverter* converter, std::int32_t* err) {
    if (!err) APS5_INVALID_ARG_EX;
    return HostGetName(converter, reinterpret_cast<UErrorCode*>(err));
}

void APS5_VABI ucnv_setFallback(UConverter* cnv, std::int8_t usesFallback) {
    HostSetFallback(cnv, usesFallback);
}

void APS5_VABI ucnv_setSubstChars(UConverter* converter, const char* subChars, std::int8_t len, std::int32_t* err) {
    if (!err) APS5_INVALID_ARG_EX;
    HostSetSubstChars(converter, subChars, len, reinterpret_cast<UErrorCode*>(err));
}

void APS5_VABI ucnv_setFromUCallBack(UConverter* converter, Icu::ConverterFromUCallback newAction,
                                     const void* newContext, Icu::ConverterFromUCallback* oldAction,
                                     const void** oldContext, std::int32_t* err) {
    if (!err) APS5_INVALID_ARG_EX;
    auto* status = reinterpret_cast<UErrorCode*>(err);
    if (U_FAILURE(*status)) return;
    UConverterFromUCallback prevHost = nullptr;
    const void* prevCtx = nullptr;
    std::shared_ptr<FromUSlot> oldSlot;
    std::shared_ptr<FromUSlot> newSlot;
    if (auto builtin = BuiltinFromU(newAction)) {
        HostSetFromUCallBack(converter, builtin, newContext, &prevHost, &prevCtx, status);
        if (U_SUCCESS(*status)) {
            std::lock_guard lock(g_cbMutex);
            auto it = g_fromCallbacks.find(converter);
            if (it != g_fromCallbacks.end()) {
                oldSlot = std::move(it->second);
                g_fromCallbacks.erase(it);
            }
        }
    } else if (newAction) {
        newSlot = std::make_shared<FromUSlot>(FromUSlot{newAction, newContext});
        HostSetFromUCallBack(converter, ForwardFromU, newSlot.get(), &prevHost, &prevCtx, status);
        if (U_SUCCESS(*status)) {
            std::lock_guard lock(g_cbMutex);
            auto& entry = g_fromCallbacks[converter];
            oldSlot = std::move(entry);
            entry = std::move(newSlot);
        }
    } else {
        HostSetFromUCallBack(converter, nullptr, newContext, &prevHost, &prevCtx, status);
    }
    if (U_SUCCESS(*status)) {
        const void* mappedCtx = nullptr;
        const auto mappedAction = HostToGuestFromU(prevHost, prevCtx, &mappedCtx);
        if (oldAction) *oldAction = mappedAction;
        if (oldContext) *oldContext = mappedCtx;
    }
}

void APS5_VABI ucnv_setToUCallBack(UConverter* converter, Icu::ConverterToUCallback newAction, const void* newContext,
                                   Icu::ConverterToUCallback* oldAction, const void** oldContext, std::int32_t* err) {
    if (!err) APS5_INVALID_ARG_EX;
    auto* status = reinterpret_cast<UErrorCode*>(err);
    if (U_FAILURE(*status)) return;
    UConverterToUCallback prevHost = nullptr;
    const void* prevCtx = nullptr;
    std::shared_ptr<ToUSlot> oldSlot;
    std::shared_ptr<ToUSlot> newSlot;
    if (auto builtin = BuiltinToU(newAction)) {
        HostSetToUCallBack(converter, builtin, newContext, &prevHost, &prevCtx, status);
        if (U_SUCCESS(*status)) {
            std::lock_guard lock(g_cbMutex);
            auto it = g_toCallbacks.find(converter);
            if (it != g_toCallbacks.end()) {
                oldSlot = std::move(it->second);
                g_toCallbacks.erase(it);
            }
        }
    } else if (newAction) {
        newSlot = std::make_shared<ToUSlot>(ToUSlot{newAction, newContext});
        HostSetToUCallBack(converter, ForwardToU, newSlot.get(), &prevHost, &prevCtx, status);
        if (U_SUCCESS(*status)) {
            std::lock_guard lock(g_cbMutex);
            auto& entry = g_toCallbacks[converter];
            oldSlot = std::move(entry);
            entry = std::move(newSlot);
        }
    } else {
        HostSetToUCallBack(converter, nullptr, newContext, &prevHost, &prevCtx, status);
    }
    if (U_SUCCESS(*status)) {
        const void* mappedCtx = nullptr;
        const auto mappedAction = HostToGuestToU(prevHost, prevCtx, &mappedCtx);
        if (oldAction) *oldAction = mappedAction;
        if (oldContext) *oldContext = mappedCtx;
    }
}

void APS5_VABI ucnv_fromUnicode(UConverter* converter, char** target, const char* targetLimit, const char16_t** source,
                                const char16_t* sourceLimit, std::int32_t* offsets, std::int8_t flush,
                                std::int32_t* err) {
    if (!err) APS5_INVALID_ARG_EX;
    HostFromUnicode(converter, target, targetLimit, source, sourceLimit, offsets, flush,
                    reinterpret_cast<UErrorCode*>(err));
}

void APS5_VABI ucnv_toUnicode(UConverter* converter, char16_t** target, const char16_t* targetLimit,
                              const char** source, const char* sourceLimit, std::int32_t* offsets, std::int8_t flush,
                              std::int32_t* err) {
    if (!err) APS5_INVALID_ARG_EX;
    HostToUnicode(converter, target, targetLimit, source, sourceLimit, offsets, flush,
                  reinterpret_cast<UErrorCode*>(err));
}

std::int32_t APS5_VABI ucnv_toUChars(UConverter* cnv, char16_t* dest, std::int32_t destCapacity, const char* src,
                                     std::int32_t srcLength, std::int32_t* errorCode) {
    if (!errorCode) APS5_INVALID_ARG_EX;
    return HostToUChars(cnv, dest, destCapacity, src, srcLength, reinterpret_cast<UErrorCode*>(errorCode));
}

void APS5_VABI ucnv_convertEx(UConverter* targetCnv, UConverter* sourceCnv, char** target, const char* targetLimit,
                              const char** source, const char* sourceLimit, char16_t* pivotStart,
                              char16_t** pivotSource, char16_t** pivotTarget, const char16_t* pivotLimit,
                              std::int8_t reset, std::int8_t flush, std::int32_t* errorCode) {
    if (!errorCode) APS5_INVALID_ARG_EX;
    HostConvertEx(targetCnv, sourceCnv, target, targetLimit, source, sourceLimit, pivotStart, pivotSource, pivotTarget,
                  pivotLimit, reset, flush, reinterpret_cast<UErrorCode*>(errorCode));
}

void APS5_VABI ucnv_cbFromUWriteBytes(Icu::ConverterFromUnicodeArgs* args, const char* source, std::int32_t length,
                                      std::int32_t offsetIndex, std::int32_t* err) {
    if (!err) APS5_INVALID_ARG_EX;
    HostCbFromUWriteBytes(reinterpret_cast<UConverterFromUnicodeArgs*>(args), source, length, offsetIndex,
                          reinterpret_cast<UErrorCode*>(err));
}

UConverter* APS5_VABI ucnv_openU_nid_postfix(const char16_t* name, std::int32_t* err) {
    if (!err) APS5_INVALID_ARG_EX;
    return HostOpenU(name, reinterpret_cast<UErrorCode*>(err));
}

UConverter* APS5_VABI ucnv_openCCSID_nid_postfix(std::int32_t codepage, std::int32_t platform, std::int32_t* err) {
    if (!err) APS5_INVALID_ARG_EX;
    return HostOpenCCSID(codepage, static_cast<UConverterPlatform>(platform), reinterpret_cast<UErrorCode*>(err));
}

UConverter* APS5_VABI ucnv_safeClone_nid_postfix(const UConverter* cnv, void* stackBuffer, std::int32_t* bufferSize,
                                                 std::int32_t* status) {
    if (!status) APS5_INVALID_ARG_EX;
    return HostSafeClone(cnv, stackBuffer, bufferSize, reinterpret_cast<UErrorCode*>(status));
}

void APS5_VABI ucnv_resetFromUnicode_nid_postfix(UConverter* converter) {
    HostResetFromUnicode(converter);
}

void APS5_VABI ucnv_resetToUnicode_nid_postfix(UConverter* converter) {
    HostResetToUnicode(converter);
}

std::int8_t APS5_VABI ucnv_getMaxCharSize_nid_postfix(const UConverter* converter) {
    return HostGetMaxCharSize(converter);
}

std::int8_t APS5_VABI ucnv_getMinCharSize_nid_postfix(const UConverter* converter) {
    return HostGetMinCharSize(converter);
}

std::int32_t APS5_VABI ucnv_getType_nid_postfix(const UConverter* converter) {
    return static_cast<std::int32_t>(HostGetType(converter));
}

std::int32_t APS5_VABI ucnv_getPlatform_nid_postfix(const UConverter* converter, std::int32_t* err) {
    if (!err) APS5_INVALID_ARG_EX;
    return static_cast<std::int32_t>(HostGetPlatform(converter, reinterpret_cast<UErrorCode*>(err)));
}

std::int32_t APS5_VABI ucnv_getCCSID_nid_postfix(const UConverter* converter, std::int32_t* err) {
    if (!err) APS5_INVALID_ARG_EX;
    return HostGetCCSID(converter, reinterpret_cast<UErrorCode*>(err));
}

std::int8_t APS5_VABI ucnv_isAmbiguous_nid_postfix(const UConverter* cnv) {
    return HostIsAmbiguous(cnv);
}

std::int8_t APS5_VABI ucnv_isFixedWidth_nid_postfix(UConverter* cnv, std::int32_t* status) {
    if (!status) APS5_INVALID_ARG_EX;
    return HostIsFixedWidth(cnv, reinterpret_cast<UErrorCode*>(status));
}

std::int8_t APS5_VABI ucnv_usesFallback_nid_postfix(const UConverter* cnv) {
    return HostUsesFallback(cnv);
}

void APS5_VABI ucnv_getSubstChars_nid_postfix(const UConverter* converter, char* subChars, std::int8_t* len,
                                              std::int32_t* err) {
    if (!err) APS5_INVALID_ARG_EX;
    HostGetSubstChars(converter, subChars, len, reinterpret_cast<UErrorCode*>(err));
}

void APS5_VABI ucnv_setSubstString_nid_postfix(UConverter* cnv, const char16_t* s, std::int32_t length,
                                               std::int32_t* err) {
    if (!err) APS5_INVALID_ARG_EX;
    HostSetSubstString(cnv, s, length, reinterpret_cast<UErrorCode*>(err));
}

void APS5_VABI ucnv_getInvalidChars_nid_postfix(const UConverter* converter, char* errBytes, std::int8_t* len,
                                                std::int32_t* err) {
    if (!err) APS5_INVALID_ARG_EX;
    HostGetInvalidChars(converter, errBytes, len, reinterpret_cast<UErrorCode*>(err));
}

void APS5_VABI ucnv_getInvalidUChars_nid_postfix(const UConverter* converter, char16_t* errUChars, std::int8_t* len,
                                                 std::int32_t* err) {
    if (!err) APS5_INVALID_ARG_EX;
    HostGetInvalidUChars(converter, errUChars, len, reinterpret_cast<UErrorCode*>(err));
}

void APS5_VABI ucnv_getStarters_nid_postfix(const UConverter* converter, std::int8_t starters[256], std::int32_t* err) {
    if (!err) APS5_INVALID_ARG_EX;
    HostGetStarters(converter, starters, reinterpret_cast<UErrorCode*>(err));
}

std::int32_t APS5_VABI ucnv_fromUCountPending_nid_postfix(const UConverter* cnv, std::int32_t* status) {
    if (!status) APS5_INVALID_ARG_EX;
    return HostFromUCountPending(cnv, reinterpret_cast<UErrorCode*>(status));
}

std::int32_t APS5_VABI ucnv_toUCountPending_nid_postfix(const UConverter* cnv, std::int32_t* status) {
    if (!status) APS5_INVALID_ARG_EX;
    return HostToUCountPending(cnv, reinterpret_cast<UErrorCode*>(status));
}

std::int32_t APS5_VABI ucnv_getNextUChar_nid_postfix(UConverter* converter, const char** source,
                                                     const char* sourceLimit, std::int32_t* err) {
    if (!err) APS5_INVALID_ARG_EX;
    return HostGetNextUChar(converter, source, sourceLimit, reinterpret_cast<UErrorCode*>(err));
}

std::int32_t APS5_VABI ucnv_fromUChars_nid_postfix(UConverter* cnv, char* dest, std::int32_t destCapacity,
                                                   const char16_t* src, std::int32_t srcLength,
                                                   std::int32_t* errorCode) {
    if (!errorCode) APS5_INVALID_ARG_EX;
    return HostFromUChars(cnv, dest, destCapacity, src, srcLength, reinterpret_cast<UErrorCode*>(errorCode));
}

std::int32_t APS5_VABI ucnv_convert_nid_postfix(const char* toConverterName, const char* fromConverterName,
                                                char* target, std::int32_t targetCapacity, const char* source,
                                                std::int32_t sourceLength, std::int32_t* errorCode) {
    if (!errorCode) APS5_INVALID_ARG_EX;
    return HostConvert(toConverterName, fromConverterName, target, targetCapacity, source, sourceLength,
                       reinterpret_cast<UErrorCode*>(errorCode));
}

std::int32_t APS5_VABI ucnv_fromAlgorithmic_nid_postfix(UConverter* cnv, std::int32_t algorithmicType, char* target,
                                                        std::int32_t targetCapacity, const char* source,
                                                        std::int32_t sourceLength, std::int32_t* errorCode) {
    if (!errorCode) APS5_INVALID_ARG_EX;
    return HostFromAlgorithmic(cnv, static_cast<UConverterType>(algorithmicType), target, targetCapacity, source,
                               sourceLength, reinterpret_cast<UErrorCode*>(errorCode));
}

std::int32_t APS5_VABI ucnv_toAlgorithmic_nid_postfix(std::int32_t algorithmicType, UConverter* cnv, char* target,
                                                      std::int32_t targetCapacity, const char* source,
                                                      std::int32_t sourceLength, std::int32_t* errorCode) {
    if (!errorCode) APS5_INVALID_ARG_EX;
    return HostToAlgorithmic(static_cast<UConverterType>(algorithmicType), cnv, target, targetCapacity, source,
                             sourceLength, reinterpret_cast<UErrorCode*>(errorCode));
}

std::int32_t APS5_VABI ucnv_flushCache_nid_postfix() {
    return HostFlushCache();
}

void APS5_VABI ucnv_enableCleanup_nid_postfix() {
    HostEnableCleanup();
}

void APS5_VABI ucnv_getFromUCallBack_nid_postfix(const UConverter* converter, Icu::ConverterFromUCallback* action,
                                                 const void** context) {
    UConverterFromUCallback hostAction = nullptr;
    const void* hostContext = nullptr;
    HostGetFromUCallBack(converter, &hostAction, &hostContext);
    const void* guestCtx = nullptr;
    const auto guestAct = HostToGuestFromU(hostAction, hostContext, &guestCtx);
    if (action) *action = guestAct;
    if (context) *context = guestCtx;
}

void APS5_VABI ucnv_getToUCallBack_nid_postfix(const UConverter* converter, Icu::ConverterToUCallback* action,
                                               const void** context) {
    UConverterToUCallback hostAction = nullptr;
    const void* hostContext = nullptr;
    HostGetToUCallBack(converter, &hostAction, &hostContext);
    const void* guestCtx = nullptr;
    const auto guestAct = HostToGuestToU(hostAction, hostContext, &guestCtx);
    if (action) *action = guestAct;
    if (context) *context = guestCtx;
}

void APS5_VABI ucnv_cbFromUWriteUChars_nid_postfix(Icu::ConverterFromUnicodeArgs* args, const char16_t** source,
                                                   const char16_t* sourceLimit, std::int32_t offsetIndex,
                                                   std::int32_t* err) {
    if (!err) APS5_INVALID_ARG_EX;
    HostCbFromUWriteUChars(reinterpret_cast<UConverterFromUnicodeArgs*>(args), source, sourceLimit, offsetIndex,
                           reinterpret_cast<UErrorCode*>(err));
}

void APS5_VABI ucnv_cbToUWriteUChars_nid_postfix(Icu::ConverterToUnicodeArgs* args, const char16_t* source,
                                                 std::int32_t length, std::int32_t offsetIndex, std::int32_t* err) {
    if (!err) APS5_INVALID_ARG_EX;
    HostCbToUWriteUChars(reinterpret_cast<UConverterToUnicodeArgs*>(args), source, length, offsetIndex,
                         reinterpret_cast<UErrorCode*>(err));
}

void APS5_VABI ucnv_cbToUWriteSub_nid_postfix(Icu::ConverterToUnicodeArgs* args, std::int32_t offsetIndex,
                                              std::int32_t* err) {
    if (!err) APS5_INVALID_ARG_EX;
    HostCbToUWriteSub(reinterpret_cast<UConverterToUnicodeArgs*>(args), offsetIndex,
                      reinterpret_cast<UErrorCode*>(err));
}

std::uint16_t APS5_VABI ucnv_io_countKnownConverters_nid_postfix(std::int32_t* errorCode) {
    if (!errorCode) APS5_INVALID_ARG_EX;
    return HostIoCountKnownConverters(reinterpret_cast<UErrorCode*>(errorCode));
}

const char* APS5_VABI ucnv_io_getConverterName_nid_postfix(const char* alias, std::int8_t* containsOption,
                                                           std::int32_t* errorCode) {
    if (!errorCode) APS5_INVALID_ARG_EX;
    return HostIoGetConverterName(alias, containsOption, reinterpret_cast<UErrorCode*>(errorCode));
}

UConverter* APS5_VABI ucnv_createConverter_nid_postfix(UConverter* myUConverter, const char* converterName,
                                                       std::int32_t* err) {
    if (!err) APS5_INVALID_ARG_EX;
    return HostCreateConverter(myUConverter, converterName, reinterpret_cast<UErrorCode*>(err));
}

UConverterSharedData* APS5_VABI ucnv_load_nid_postfix(void* args, std::int32_t* err) {
    if (!err) APS5_INVALID_ARG_EX;
    return HostLoad(static_cast<UConverterLoadArgs*>(args), reinterpret_cast<UErrorCode*>(err));
}

void APS5_VABI ucnv_unload_nid_postfix(UConverterSharedData* sharedData) {
    HostUnload(sharedData);
}

}
