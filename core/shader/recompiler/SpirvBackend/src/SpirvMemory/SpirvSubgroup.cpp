#include "SpirvBackend/SpirvEmitter.hpp"
#include "SpirvBackend/SpirvEmitterHelpers.hpp"
#include "SpirvBackend/SpirvMemory/SpirvSubgroup.hpp"
#include <algorithm>
#include <array>
#include <span>
#include <spirv/unified1/GLSL.std.450.h>
#include <spirv/unified1/spirv.hpp>
#include <stdexcept>
#include <string>
#include <SpirvBackend/SpirvEmitterInstructions.hpp>
#include <SpirvBackend/SpirvEmitterState.hpp>
#include <SpirvBackend/SpirvMemory/SpirvConstants.hpp>
#include <SpirvBackend/SpirvMemory/SpirvTypes.hpp>

namespace ShaderRecompiler
{
    struct SpirvEmitterState;

    namespace {

        std::uint32_t HostInvocationId(SpirvEmitterState& state) {
            if (HostSubgroupSingleLane(state)) return ConstantU32(state, 0u);
            if (state.subgroupLocalInvocationIdVariable == 0) {
                FailEmit("SubgroupLocalInvocationId was not declared before function emission");
            }
            const auto value = state.module.AllocateId();
            state.module.AddFunction(spv::OpLoad, TypeU32(state), value, state.subgroupLocalInvocationIdVariable);
            return value;
        }

        std::uint32_t SpannedLane(SpirvEmitterState& state) {
            return EmitBinaryU32(state, spv::OpBitwiseAnd, EmitLocalInvocationIndex(state), ConstantU32(state, 63u));
        }

        std::uint32_t SpannedSlot(SpirvEmitterState& state, std::uint32_t index) {
            if (state.spannedExchangeVariable == 0u) {
                state.spannedExchangeVariable = state.module.DefineGlobalVariable(TypeU32ArrayPointer(state, spv::StorageClassWorkgroup, 64u), spv::StorageClassWorkgroup);
                state.module.AddName(state.spannedExchangeVariable, "wave_exchange");
            }
            const auto pointer = state.module.AllocateId();
            state.module.AddFunction(spv::OpAccessChain, TypeU32ElementPointer(state, spv::StorageClassWorkgroup), pointer, state.spannedExchangeVariable, index);
            return pointer;
        }

        void SpannedBarrier(SpirvEmitterState& state) {
            state.module.AddFunction(spv::OpControlBarrier, ConstantU32(state, spv::ScopeWorkgroup), ConstantU32(state, spv::ScopeWorkgroup), ConstantU32(state, spv::MemorySemanticsAcquireReleaseMask | spv::MemorySemanticsWorkgroupMemoryMask));
        }

        std::uint32_t SpannedLoad(SpirvEmitterState& state, std::uint32_t index) {
            const auto value = state.module.AllocateId();
            state.module.AddFunction(spv::OpLoad, TypeU32(state), value, SpannedSlot(state, index));
            return value;
        }

        std::uint32_t SpannedBallotSlot(SpirvEmitterState& state, std::uint32_t index) {
            if (state.spannedBallotVariable == 0u) {
                state.spannedBallotVariable = state.module.DefineGlobalVariable(TypeU32ArrayPointer(state, spv::StorageClassWorkgroup, 4u), spv::StorageClassWorkgroup);
                state.module.AddName(state.spannedBallotVariable, "wave_ballot");
            }
            const auto pointer = state.module.AllocateId();
            state.module.AddFunction(spv::OpAccessChain, TypeU32ElementPointer(state, spv::StorageClassWorkgroup), pointer, state.spannedBallotVariable, index);
            return pointer;
        }

        std::uint32_t SpannedBallotParity(SpirvEmitterState& state) {
            if (state.spannedBallotParityVariable == 0u) {
                state.spannedBallotParityVariable = state.module.DefineInitializedGlobalVariable(TypePointer(state, spv::StorageClassPrivate, TypeU32(state)), spv::StorageClassPrivate, ConstantU32(state, 0u));
                state.module.AddName(state.spannedBallotParityVariable, "wave_ballot_parity");
            }
            return state.spannedBallotParityVariable;
        }

        void SpannedBallotSmallSubgroups(SpirvEmitterState& state, std::uint32_t result, std::uint32_t predicate) {
            const auto lane = SpannedLane(state);
            SpannedBarrier(state);
            state.module.AddFunction(spv::OpAtomicStore, SpannedSlot(state, EmitBinaryU32(state, spv::OpBitwiseAnd, lane, ConstantU32(state, 1u))), ConstantU32(state, spv::ScopeWorkgroup), ConstantU32(state, spv::MemorySemanticsMaskNone), ConstantU32(state, 0u));
            SpannedBarrier(state);
            const auto bit = Binary(state, spv::OpShiftLeftLogical, TypeU32(state), ConstantU32(state, 1u), EmitBinaryU32(state, spv::OpBitwiseAnd, lane, ConstantU32(state, 31u)));
            const auto previous = state.module.AllocateId();
            state.module.AddFunction(spv::OpAtomicOr, TypeU32(state), previous, SpannedSlot(state, EmitBinaryU32(state, spv::OpShiftRightLogical, lane, ConstantU32(state, 5u))), ConstantU32(state, spv::ScopeWorkgroup), ConstantU32(state, spv::MemorySemanticsMaskNone), Select(state, TypeU32(state), predicate, bit, ConstantU32(state, 0u)));
            SpannedBarrier(state);
            const auto low = SpannedLoad(state, ConstantU32(state, 0u));
            const auto high = SpannedLoad(state, ConstantU32(state, 1u));
            state.module.AddFunction(spv::OpCompositeConstruct, TypeU32Vector(state, 4u), result, low, high, ConstantU32(state, 0u), ConstantU32(state, 0u));
        }

        void SpannedBallot(SpirvEmitterState& state, std::uint32_t result, std::uint32_t predicate) {
            const auto lane = SpannedLane(state);
            const auto native = state.module.AllocateId();
            EmitHostSubgroupBallot(state, native, predicate);
            const auto half = state.module.AllocateId();
            state.module.AddFunction(spv::OpCompositeExtract, TypeU32(state), half, native, 0u);
            const auto parityVariable = SpannedBallotParity(state);
            const auto parity = state.module.AllocateId();
            state.module.AddFunction(spv::OpLoad, TypeU32(state), parity, parityVariable);
            const auto base = EmitBinaryU32(state, spv::OpShiftLeftLogical, EmitBinaryU32(state, spv::OpBitwiseAnd, parity, ConstantU32(state, 1u)), ConstantU32(state, 1u));
            const auto own = EmitAddU32(state, base, EmitBinaryU32(state, spv::OpShiftRightLogical, lane, ConstantU32(state, 5u)));
            state.module.AddFunction(spv::OpAtomicStore, SpannedBallotSlot(state, own), ConstantU32(state, spv::ScopeWorkgroup), ConstantU32(state, spv::MemorySemanticsMaskNone), half);
            SpannedBarrier(state);
            const auto low = state.module.AllocateId();
            state.module.AddFunction(spv::OpLoad, TypeU32(state), low, SpannedBallotSlot(state, base));
            const auto high = state.module.AllocateId();
            state.module.AddFunction(spv::OpLoad, TypeU32(state), high, SpannedBallotSlot(state, EmitBinaryU32(state, spv::OpBitwiseOr, base, ConstantU32(state, 1u))));
            state.module.AddFunction(spv::OpStore, parityVariable, EmitBinaryU32(state, spv::OpBitwiseXor, parity, ConstantU32(state, 1u)));
            state.module.AddFunction(spv::OpCompositeConstruct, TypeU32Vector(state, 4u), result, low, high, ConstantU32(state, 0u), ConstantU32(state, 0u));
        }

        enum class SpannedElementKind {
            Unsupported,
            Bool,
            U32,
            Bitcast32,
            Scalar64,
        };

        struct SpannedShuffleLayout {
            SpannedElementKind kind = SpannedElementKind::Unsupported;
            std::uint32_t elementType = 0u;
            std::uint32_t components = 0u;
        };

        SpannedShuffleLayout ClassifySpannedShuffleType(const SpirvEmitterState& state, std::uint32_t type) {
            if (type == 0u) return {};
            const auto boolType = state.module.FindType(spv::OpTypeBool);
            const auto u32Type = state.module.FindType(spv::OpTypeInt, 32u, 0u);
            const auto i32Type = state.module.FindType(spv::OpTypeInt, 32u, 1u);
            const auto f32Type = state.module.FindType(spv::OpTypeFloat, 32u);
            if (type == boolType) return {SpannedElementKind::Bool, boolType, 1u};
            if (type == u32Type) return {SpannedElementKind::U32, u32Type, 1u};
            if (type == f32Type || type == i32Type) return {SpannedElementKind::Bitcast32, type, 1u};

            const auto u64Type = state.module.FindType(spv::OpTypeInt, 64u, 0u);
            const auto i64Type = state.module.FindType(spv::OpTypeInt, 64u, 1u);
            const auto f64Type = state.module.FindType(spv::OpTypeFloat, 64u);
            if ((u64Type != 0u && type == u64Type) || (i64Type != 0u && type == i64Type) || (f64Type != 0u && type == f64Type)) {
                return {SpannedElementKind::Scalar64, type, 2u};
            }

            if (u32Type != 0u) {
                for (std::uint32_t count = 2u; count <= 4u; ++count) {
                    if (state.module.FindType(spv::OpTypeVector, u32Type, count) == type) {
                        return {SpannedElementKind::U32, u32Type, count};
                    }
                }
                if (state.module.FindType(spv::OpTypeStruct, u32Type, u32Type) == type) {
                    return {SpannedElementKind::U32, u32Type, 2u};
                }
            }
            if (i32Type != 0u) {
                for (std::uint32_t count = 2u; count <= 4u; ++count) {
                    if (state.module.FindType(spv::OpTypeVector, i32Type, count) == type) {
                        return {SpannedElementKind::Bitcast32, i32Type, count};
                    }
                }
                if (state.module.FindType(spv::OpTypeStruct, i32Type, i32Type) == type) {
                    return {SpannedElementKind::Bitcast32, i32Type, 2u};
                }
            }
            if (f32Type != 0u) {
                for (std::uint32_t count = 2u; count <= 4u; ++count) {
                    if (state.module.FindType(spv::OpTypeVector, f32Type, count) == type) {
                        return {SpannedElementKind::Bitcast32, f32Type, count};
                    }
                }
            }
            if (boolType != 0u) {
                for (std::uint32_t count = 2u; count <= 4u; ++count) {
                    if (state.module.FindType(spv::OpTypeVector, boolType, count) == type) {
                        return {SpannedElementKind::Bool, boolType, count};
                    }
                }
            }
            return {};
        }

        std::uint32_t SpannedExchangeWord(SpirvEmitterState& state, std::uint32_t ownSlot, std::uint32_t targetSlot, std::uint32_t word) {
            SpannedBarrier(state);
            state.module.AddFunction(spv::OpStore, ownSlot, word);
            SpannedBarrier(state);
            const auto read = state.module.AllocateId();
            state.module.AddFunction(spv::OpLoad, TypeU32(state), read, targetSlot);
            return read;
        }

        std::uint32_t SpannedEncodeScalar(SpirvEmitterState& state, SpannedElementKind kind, std::uint32_t value) {
            if (kind == SpannedElementKind::Bool) return Select(state, TypeU32(state), value, ConstantU32(state, 1u), ConstantU32(state, 0u));
            if (kind == SpannedElementKind::Bitcast32) return Unary(state, spv::OpBitcast, TypeU32(state), value);
            return value;
        }

        void SpannedDecodeScalar(SpirvEmitterState& state, SpannedElementKind kind, std::uint32_t type, std::uint32_t result, std::uint32_t word) {
            if (kind == SpannedElementKind::Bool) state.module.AddFunction(spv::OpINotEqual, type, result, word, ConstantU32(state, 0u));
            else if (kind == SpannedElementKind::Bitcast32) state.module.AddFunction(spv::OpBitcast, type, result, word);
            else state.module.AddFunction(spv::OpCopyObject, type, result, word);
        }

        void SpannedShuffle(SpirvEmitterState& state, std::uint32_t type, std::uint32_t result, std::uint32_t value, std::uint32_t lane) {
            const auto layout = ClassifySpannedShuffleType(state, type);
            if (layout.kind == SpannedElementKind::Unsupported) {
                FailEmit("spanned wave shuffle received an unrecognized value type");
            }
            const auto ownSlot = SpannedSlot(state, SpannedLane(state));
            const auto targetSlot = SpannedSlot(state, EmitBinaryU32(state, spv::OpBitwiseAnd, lane, ConstantU32(state, 63u)));
            if (layout.kind == SpannedElementKind::Scalar64) {
                const auto pairType = TypeU32Vector(state, 2u);
                const auto packed = Unary(state, spv::OpBitcast, pairType, value);
                const auto low = state.module.AllocateId();
                const auto high = state.module.AllocateId();
                state.module.AddFunction(spv::OpCompositeExtract, TypeU32(state), low, packed, 0u);
                state.module.AddFunction(spv::OpCompositeExtract, TypeU32(state), high, packed, 1u);
                const auto exchangedLow = SpannedExchangeWord(state, ownSlot, targetSlot, low);
                const auto exchangedHigh = SpannedExchangeWord(state, ownSlot, targetSlot, high);
                const auto rebuilt = state.module.AllocateId();
                state.module.AddFunction(spv::OpCompositeConstruct, pairType, rebuilt, exchangedLow, exchangedHigh);
                state.module.AddFunction(spv::OpBitcast, type, result, rebuilt);
                return;
            }
            if (layout.components == 1u) {
                const auto word = SpannedEncodeScalar(state, layout.kind, value);
                const auto read = SpannedExchangeWord(state, ownSlot, targetSlot, word);
                SpannedDecodeScalar(state, layout.kind, type, result, read);
                return;
            }
            std::array<std::uint32_t, 4> exchanged{};
            for (std::uint32_t index = 0u; index < layout.components; ++index) {
                const auto elem = state.module.AllocateId();
                state.module.AddFunction(spv::OpCompositeExtract, layout.elementType, elem, value, index);
                const auto word = SpannedEncodeScalar(state, layout.kind, elem);
                const auto read = SpannedExchangeWord(state, ownSlot, targetSlot, word);
                if (layout.kind == SpannedElementKind::U32) {
                    exchanged[index] = read;
                } else {
                    const auto decoded = state.module.AllocateId();
                    SpannedDecodeScalar(state, layout.kind, layout.elementType, decoded, read);
                    exchanged[index] = decoded;
                }
            }
            state.module.AddFunction(spv::OpCompositeConstruct, type, result,
                                     std::span<const std::uint32_t>(exchanged.data(), layout.components));
        }

    }

    bool HostSubgroupSingleLane(const SpirvEmitterState& state) {
        return state.hostSubgroupSize == 1u;
    }

    void EmitSubgroupBallot(SpirvEmitterState& state, std::uint32_t result, std::uint32_t predicate) {
        if (state.spannedWave) {
            if (state.spannedAnySubgroup) SpannedBallotSmallSubgroups(state, result, predicate);
            else SpannedBallot(state, result, predicate);
            return;
        }
        EmitHostSubgroupBallot(state, result, predicate);
    }

    void EmitHostSubgroupBallot(SpirvEmitterState& state, std::uint32_t result, std::uint32_t predicate) {
        if (HostSubgroupSingleLane(state)) {
            const auto zero = ConstantU32(state, 0u);
            const auto own = Select(state, TypeU32(state), predicate, ConstantU32(state, 1u), zero);
            state.module.AddFunction(spv::OpCompositeConstruct, TypeU32Vector(state, 4u), result, own, zero, zero, zero);
            return;
        }
        state.module.AddSubgroupBallot(TypeU32Vector(state, 4u), result, ConstantU32(state, spv::ScopeSubgroup), predicate);
    }

    void EmitSubgroupBallotFindLsb(SpirvEmitterState& state, std::uint32_t result, std::uint32_t ballot) {
        if (state.spannedWave) {
            const auto low = state.module.AllocateId();
            const auto high = state.module.AllocateId();
            state.module.AddFunction(spv::OpCompositeExtract, TypeU32(state), low, ballot, 0u);
            state.module.AddFunction(spv::OpCompositeExtract, TypeU32(state), high, ballot, 1u);
            const auto lowFirst = state.module.AllocateId();
            const auto highFirst = state.module.AllocateId();
            state.module.AddFunction(spv::OpExtInst, TypeU32(state), lowFirst, GlslStd450(state), GLSLstd450FindILsb, low);
            state.module.AddFunction(spv::OpExtInst, TypeU32(state), highFirst, GlslStd450(state), GLSLstd450FindILsb, high);
            const auto lowActive = Binary(state, spv::OpINotEqual, TypeBool(state), low, ConstantU32(state, 0u));
            state.module.AddFunction(spv::OpSelect, TypeU32(state), result, lowActive, lowFirst, EmitAddU32(state, highFirst, ConstantU32(state, 32u)));
            return;
        }
        if (HostSubgroupSingleLane(state)) {
            const auto own = state.module.AllocateId();
            state.module.AddFunction(spv::OpCompositeExtract, TypeU32(state), own, ballot, 0u);
            state.module.AddFunction(spv::OpExtInst, TypeU32(state), result, GlslStd450(state), GLSLstd450FindILsb, own);
            return;
        }
        state.module.AddFunction(spv::OpGroupNonUniformBallotFindLSB, TypeU32(state), result, ConstantU32(state, spv::ScopeSubgroup), ballot);
    }

    void EmitSubgroupShuffle(SpirvEmitterState& state, std::uint32_t type, std::uint32_t result, std::uint32_t value, std::uint32_t lane) {
        if (state.spannedWave) {
            SpannedShuffle(state, type, result, value, lane);
            return;
        }
        if (HostSubgroupSingleLane(state)) {
            state.module.AddFunction(spv::OpCopyObject, type, result, value);
            return;
        }
        state.module.AddFunction(spv::OpGroupNonUniformShuffle, type, result, ConstantU32(state, spv::ScopeSubgroup), value, lane);
    }

    bool EmitWaveSum(SpirvEmitterState& state, std::uint32_t result, std::uint32_t value) {
        if (state.spannedWave || HostSubgroupSingleLane(state)) return false;
        const auto supports = [&](spv::Capability capability) {
            return std::find(state.supportedCapabilities.begin(), state.supportedCapabilities.end(), static_cast<std::uint32_t>(capability)) != state.supportedCapabilities.end();
        };
        const auto cluster = std::min(state.hostSubgroupSize, state.program.WaveSize() / state.laneCount);
        const bool clustered = cluster < state.hostSubgroupSize;
        if (!supports(spv::CapabilityGroupNonUniformArithmetic) || (clustered && !supports(spv::CapabilityGroupNonUniformClustered))) return false;
        state.module.EmitCapability(spv::CapabilityGroupNonUniformArithmetic);
        if (!clustered) {
            state.module.AddFunction(spv::OpGroupNonUniformIAdd, TypeU32(state), result, ConstantU32(state, spv::ScopeSubgroup), static_cast<std::uint32_t>(spv::GroupOperationReduce), value);
            return true;
        }
        state.module.EmitCapability(spv::CapabilityGroupNonUniformClustered);
        state.module.AddFunction(spv::OpGroupNonUniformIAdd, TypeU32(state), result, ConstantU32(state, spv::ScopeSubgroup), static_cast<std::uint32_t>(spv::GroupOperationClusteredReduce), value, ConstantU32(state, cluster));
        return true;
    }

    void EmitSubgroupShuffleInHalf(SpirvEmitterState& state, std::uint32_t type, std::uint32_t result, std::uint32_t value, std::uint32_t lane) {
        if (!state.spannedWave) {
            EmitSubgroupShuffle(state, type, result, value, EmitHostSubgroupLane(state, lane));
            return;
        }
        const bool exchangeable = ClassifySpannedShuffleType(state, type).kind != SpannedElementKind::Unsupported;
        if (state.spannedAnySubgroup || (state.spannedShuffleThroughMemory && exchangeable)) {
            const auto half = EmitBinaryU32(state, spv::OpBitwiseAnd, SpannedLane(state), ConstantU32(state, 32u));
            SpannedShuffle(state, type, result, value, EmitBinaryU32(state, spv::OpBitwiseOr, half, EmitBinaryU32(state, spv::OpBitwiseAnd, lane, ConstantU32(state, 31u))));
            return;
        }
        state.module.AddFunction(spv::OpGroupNonUniformShuffle, type, result, ConstantU32(state, spv::ScopeSubgroup), value, EmitBinaryU32(state, spv::OpBitwiseAnd, lane, ConstantU32(state, 31u)));
    }

    void EmitSubgroupElect(SpirvEmitterState& state, std::uint32_t result) {
        if (HostSubgroupSingleLane(state)) {
            state.module.AddFunction(spv::OpCopyObject, TypeBool(state), result, ConstantBool(state, true));
            return;
        }
        state.module.AddFunction(spv::OpGroupNonUniformElect, TypeBool(state), result, ConstantU32(state, spv::ScopeSubgroup));
    }

    std::uint32_t EmitSubgroupLocalInvocationId(SpirvEmitterState& state) {
        if (state.spannedWave) return SpannedLane(state);
        const auto value = HostInvocationId(state);
        if (state.splitSubgroup) return EmitBinaryU32(state, spv::OpBitwiseAnd, value, ConstantU32(state, 31u));
        return state.laneHalf == 0 ? value : EmitAddU32(state, value, ConstantU32(state, 32));
    }

    std::uint32_t EmitHostSubgroupLane(SpirvEmitterState& state, std::uint32_t lane) {
        if (state.spannedWave) return lane;
        if (!state.splitSubgroup) return lane;
        const auto base = EmitBinaryU32(state, spv::OpBitwiseAnd, HostInvocationId(state), ConstantU32(state, ~31u));
        return EmitAddU32(state, base, lane);
    }

    std::uint32_t EmitWaveBallot(SpirvEmitterState& state, std::uint32_t ballot) {
        if (!state.splitSubgroup) return ballot;
        const auto word = EmitBinaryU32(state, spv::OpShiftRightLogical, HostInvocationId(state), ConstantU32(state, 5u));
        const auto mask = state.module.AllocateId();
        const auto result = state.module.AllocateId();
        state.module.AddFunction(spv::OpVectorExtractDynamic, TypeU32(state), mask, ballot, word);
        state.module.AddFunction(spv::OpCompositeConstruct, TypeU32Vector(state, 4u), result, mask, ConstantU32(state, 0u), ConstantU32(state, 0u), ConstantU32(state, 0u));
        return result;
    }

    DppTargetLane EmitDppGroupPermTargetLane(SpirvEmitterState& state, std::uint32_t subid, std::uint32_t control, std::uint32_t laneBits) {
        const std::uint32_t laneMask = (1u << laneBits) - 1u;
        const auto groupBase = state.module.AllocateId();
        const auto lane = state.module.AllocateId();
        const auto shift = state.module.AllocateId();
        const auto selectedRaw = state.module.AllocateId();
        const auto selected = state.module.AllocateId();
        const auto target = state.module.AllocateId();
        state.module.AddFunction(spv::OpBitwiseAnd, TypeU32(state), groupBase, subid, ConstantU32(state, ~laneMask));
        state.module.AddFunction(spv::OpBitwiseAnd, TypeU32(state), lane, subid, ConstantU32(state, laneMask));
        state.module.AddFunction(spv::OpIMul, TypeU32(state), shift, lane, ConstantU32(state, laneBits));
        state.module.AddFunction(spv::OpShiftRightLogical, TypeU32(state), selectedRaw, ConstantU32(state, control), shift);
        state.module.AddFunction(spv::OpBitwiseAnd, TypeU32(state), selected, selectedRaw, ConstantU32(state, laneMask));
        state.module.AddFunction(spv::OpBitwiseOr, TypeU32(state), target, groupBase, selected);
        return {target, ConstantBool(state, true)};
    }

    DppTargetLane EmitDppRowShiftTargetLane(SpirvEmitterState& state, std::uint32_t subid, std::uint32_t amount, bool left) {
        const auto row = state.module.AllocateId();
        const auto lane = state.module.AllocateId();
        const auto laneShifted = state.module.AllocateId();
        const auto target = state.module.AllocateId();
        const auto valid = state.module.AllocateId();
        state.module.AddFunction(spv::OpBitwiseAnd, TypeU32(state), row, subid, ConstantU32(state, 0xfffffff0u));
        state.module.AddFunction(spv::OpBitwiseAnd, TypeU32(state), lane, subid, ConstantU32(state, 15));
        if (left) {
            state.module.AddFunction(spv::OpIAdd, TypeU32(state), laneShifted, lane, ConstantU32(state, amount));
            state.module.AddFunction(spv::OpULessThan, TypeBool(state), valid, lane, ConstantU32(state, 16u - amount));
        } else {
            state.module.AddFunction(spv::OpISub, TypeU32(state), laneShifted, lane, ConstantU32(state, amount));
            state.module.AddFunction(spv::OpUGreaterThanEqual, TypeBool(state), valid, lane, ConstantU32(state, amount));
        }
        state.module.AddFunction(spv::OpBitwiseOr, TypeU32(state), target, row, laneShifted);
        return {target, valid};
    }

    DppTargetLane EmitDppRowRotateRightTargetLane(SpirvEmitterState& state, std::uint32_t subid, std::uint32_t amount) {
        const auto row = state.module.AllocateId();
        const auto lane = state.module.AllocateId();
        const auto inHigh = state.module.AllocateId();
        const auto minus = state.module.AllocateId();
        const auto plus = state.module.AllocateId();
        const auto selected = state.module.AllocateId();
        const auto target = state.module.AllocateId();
        state.module.AddFunction(spv::OpBitwiseAnd, TypeU32(state), row, subid, ConstantU32(state, 0xfffffff0u));
        state.module.AddFunction(spv::OpBitwiseAnd, TypeU32(state), lane, subid, ConstantU32(state, 15));
        state.module.AddFunction(spv::OpUGreaterThanEqual, TypeBool(state), inHigh, lane, ConstantU32(state, amount));
        state.module.AddFunction(spv::OpISub, TypeU32(state), minus, lane, ConstantU32(state, amount));
        state.module.AddFunction(spv::OpIAdd, TypeU32(state), plus, lane, ConstantU32(state, 16u - amount));
        state.module.AddFunction(spv::OpSelect, TypeU32(state), selected, inHigh, minus, plus);
        state.module.AddFunction(spv::OpBitwiseOr, TypeU32(state), target, row, selected);
        return {target, ConstantBool(state, true)};
    }

    DppTargetLane EmitDppMirrorTargetLane(SpirvEmitterState& state, std::uint32_t subid, bool halfRow) {
        const std::uint32_t baseMask = halfRow ? 0xfffffff8u : 0xfffffff0u;
        const std::uint32_t laneMask = halfRow ? 7u : 15u;
        const auto base = state.module.AllocateId();
        const auto lane = state.module.AllocateId();
        const auto mirrored = state.module.AllocateId();
        const auto target = state.module.AllocateId();
        state.module.AddFunction(spv::OpBitwiseAnd, TypeU32(state), base, subid, ConstantU32(state, baseMask));
        state.module.AddFunction(spv::OpBitwiseAnd, TypeU32(state), lane, subid, ConstantU32(state, laneMask));
        state.module.AddFunction(spv::OpISub, TypeU32(state), mirrored, ConstantU32(state, laneMask), lane);
        state.module.AddFunction(spv::OpBitwiseOr, TypeU32(state), target, base, mirrored);
        return {target, ConstantBool(state, true)};
    }

    DppTargetLane EmitDppTargetLane(SpirvEmitterState& state, std::uint32_t control) {
        const auto subid = EmitSubgroupLocalInvocationId(state);
        if ((control & DppMoveFlags::Lanes8) != 0u) {
            return EmitDppGroupPermTargetLane(state, subid, control & ~DppMoveFlags::Lanes8, 3u);
        }
        if (control <= 0xffu) {
            return EmitDppGroupPermTargetLane(state, subid, control, 2u);
        }
        if (control >= 0x101u && control <= 0x10fu) {
            return EmitDppRowShiftTargetLane(state, subid, control & 0xfu, true);
        }
        if (control >= 0x111u && control <= 0x11fu) {
            return EmitDppRowShiftTargetLane(state, subid, control & 0xfu, false);
        }
        if (control >= 0x121u && control <= 0x12fu) {
            return EmitDppRowRotateRightTargetLane(state, subid, control & 0xfu);
        }
        if (control == 0x140u) {
            return EmitDppMirrorTargetLane(state, subid, false);
        }
        if (control == 0x141u) {
            return EmitDppMirrorTargetLane(state, subid, true);
        }
        if (control >= 0x150u && control <= 0x15fu) {
            const auto row = state.module.AllocateId();
            const auto target = state.module.AllocateId();
            state.module.AddFunction(spv::OpBitwiseAnd, TypeU32(state), row, subid, ConstantU32(state, 0xfffffff0u));
            state.module.AddFunction(spv::OpBitwiseOr, TypeU32(state), target, row, ConstantU32(state, control & 0xfu));
            return {target, ConstantBool(state, true)};
        }
        if (control >= 0x160u && control <= 0x16fu) {
            const auto target = state.module.AllocateId();
            state.module.AddFunction(spv::OpBitwiseXor, TypeU32(state), target, subid, ConstantU32(state, control & 0xfu));
            return {target, ConstantBool(state, true)};
        }
        FailEmit("DPP control " + std::to_string(control) + " is not supported");
    }

    bool DppQuadRead(const SpirvEmitterState& state, std::uint32_t control) {
        return control <= 0xffu && StageOf(state) == IrShaderStage::Pixel && !HostSubgroupSingleLane(state) && std::ranges::find(state.supportedCapabilities, static_cast<std::uint32_t>(spv::CapabilityGroupNonUniformQuad)) != state.supportedCapabilities.end();
    }

    std::uint32_t EmitDppQuadRead(SpirvEmitterState& state, std::uint32_t type, std::uint32_t value, std::uint32_t control) {
        state.module.EmitCapability(spv::CapabilityGroupNonUniformQuad);
        if (control == (control & 3u) * 0x55u) {
            const auto broadcast = state.module.AllocateId();
            state.module.AddFunction(spv::OpGroupNonUniformQuadBroadcast, type, broadcast, ConstantU32(state, spv::ScopeSubgroup), value, ConstantU32(state, control & 3u));
            return broadcast;
        }
        const auto quadLane = EmitBinaryU32(state, spv::OpBitwiseAnd, EmitSubgroupLocalInvocationId(state), ConstantU32(state, 3u));
        const auto shift = EmitBinaryU32(state, spv::OpShiftLeftLogical, quadLane, ConstantU32(state, 1u));
        const auto source = EmitBinaryU32(state, spv::OpBitwiseAnd, EmitBinaryU32(state, spv::OpShiftRightLogical, ConstantU32(state, control), shift), ConstantU32(state, 3u));
        std::uint32_t result = 0;
        for (std::uint32_t lane = 0; lane < 4u; ++lane) {
            const auto broadcast = state.module.AllocateId();
            state.module.AddFunction(spv::OpGroupNonUniformQuadBroadcast, type, broadcast, ConstantU32(state, spv::ScopeSubgroup), value, ConstantU32(state, lane));
            result = lane == 0u ? broadcast : Select(state, type, Binary(state, spv::OpIEqual, TypeBool(state), source, ConstantU32(state, lane)), broadcast, result);
        }
        return result;
    }

    std::uint32_t EmitBallotLaneActiveBool(SpirvEmitterState& state, std::uint32_t ballot, std::uint32_t lane) {
        const auto waveSize = state.program.WaveSize();
        const auto low = state.module.AllocateId();
        state.module.AddFunction(spv::OpCompositeExtract, TypeU32(state), low, ballot, 0u);
        std::uint32_t mask = low;
        if (waveSize == 64u) {
            const auto high = state.module.AllocateId();
            const auto inHigh = state.module.AllocateId();
            const auto selected = state.module.AllocateId();
            state.module.AddFunction(spv::OpCompositeExtract, TypeU32(state), high, ballot, 1u);
            state.module.AddFunction(spv::OpUGreaterThanEqual, TypeBool(state), inHigh, lane, ConstantU32(state, 32));
            state.module.AddFunction(spv::OpSelect, TypeU32(state), selected, inHigh, high, low);
            mask = selected;
        }
        const auto laneLow = state.module.AllocateId();
        const auto bit = state.module.AllocateId();
        state.module.AddFunction(spv::OpBitwiseAnd, TypeU32(state), laneLow, lane, ConstantU32(state, 31));
        state.module.AddFunction(spv::OpShiftLeftLogical, TypeU32(state), bit, ConstantU32(state, 1), laneLow);
        const auto hit = state.module.AllocateId();
        const auto active = state.module.AllocateId();
        const auto inRange = state.module.AllocateId();
        const auto result = state.module.AllocateId();
        state.module.AddFunction(spv::OpBitwiseAnd, TypeU32(state), hit, mask, bit);
        state.module.AddFunction(spv::OpINotEqual, TypeBool(state), active, hit, ConstantU32(state, 0));
        state.module.AddFunction(spv::OpULessThan, TypeBool(state), inRange, lane, ConstantU32(state, waveSize));
        state.module.AddFunction(spv::OpLogicalAnd, TypeBool(state), result, active, inRange);
        return result;
    }

    std::uint32_t EmitSubgroupLaneActiveBool(SpirvEmitterState& state, std::uint32_t lane) {
        const auto activeBallot = state.module.AllocateId();
        EmitSubgroupBallot(state, activeBallot, ConstantBool(state, true));
        return EmitBallotLaneActiveBool(state, EmitWaveBallot(state, activeBallot), lane);
    }
}
