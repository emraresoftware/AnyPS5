#include "SpirvBackend/SpirvEmitterState.hpp"
#include "SpirvBackend/SpirvMemory/SpirvConstants.hpp"
#include "SpirvBackend/SpirvMemory/SpirvSubgroup.hpp"
#include "SpirvBackend/SpirvMemory/SpirvTypes.hpp"
#include "SpirvBackend/SpirvSpannedUniformity.hpp"
#include <spirv/unified1/spirv.hpp>
#if ANYPS5_ENABLE_SPIRV_TOOLS
#include <spirv-tools/libspirv.hpp>
#endif
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <string>
#include <vector>

namespace {

using namespace ShaderRecompiler;

bool g_failed = false;

void ValidateModule(const char* name, bool emitInt64, const std::function<void(SpirvEmitterState&, std::uint32_t)>& body) {
    IrProgram program;
    program.Resources().stage = IrShaderStage::Compute;
    program.SetWaveSize(64u);
    ShaderStageInputInfo inputInfo{};
    SpirvEmitterState state(program, inputInfo);
    state.spannedWave = true;
    state.spannedAnySubgroup = true;
    state.spannedShuffleThroughMemory = true;
    state.module.EmitCapability(spv::CapabilityShader);
    if (emitInt64) state.module.EmitCapability(spv::CapabilityInt64);
    state.module.AddMemoryModel(spv::AddressingModelLogical, spv::MemoryModelGLSL450);

    const auto localIdxVar = state.module.DefineGlobalVariable(TypePointer(state, spv::StorageClassInput, TypeU32(state)), spv::StorageClassInput);
    state.module.AddAnnotation(spv::OpDecorate, localIdxVar, spv::DecorationBuiltIn, spv::BuiltInLocalInvocationIndex);
    SpirvInputBinding localBinding{};
    localBinding.kind = StageInputKind::LocalInvocationIndex;
    localBinding.variableId = localIdxVar;
    state.inputs.push_back(localBinding);
    state.interfaceVariables.push_back(localIdxVar);

    const auto mainId = state.module.AllocateId();
    state.module.EmitEntryPoint(spv::ExecutionModelGLCompute, mainId, "main", state.interfaceVariables);
    state.module.AddExecutionMode(mainId, spv::ExecutionModeLocalSize, 64u, 1u, 1u);

    const auto entryLabel = state.module.AllocateId();
    state.module.AddFunction(spv::OpFunction, TypeVoid(state), mainId, spv::FunctionControlMaskNone, TypeFunction(state));
    state.module.AddFunction(spv::OpLabel, entryLabel);
    const auto lane = ConstantU32(state, 7u);
    body(state, lane);
    state.module.AddFunction(spv::OpReturn);
    state.module.AddFunction(spv::OpFunctionEnd);

    const auto words = state.module.Finalize();
    if (const auto reason = SpannedBarrierInDivergentFlow(words, {})) {
        std::fprintf(stderr, "%s: unexpected spanned uniformity rejection: %s\n", name, reason->c_str());
        g_failed = true;
        return;
    }
#if ANYPS5_ENABLE_SPIRV_TOOLS
    spvtools::SpirvTools tools(SPV_ENV_VULKAN_1_1);
    std::string diagnostic;
    tools.SetMessageConsumer([&](spv_message_level_t, const char*, const spv_position_t&, const char* message) {
        if (!diagnostic.empty()) diagnostic += '\n';
        diagnostic += message;
    });
    if (!tools.Validate(words)) {
        std::fprintf(stderr, "%s: SPIR-V validation failed:\n%s\n", name, diagnostic.c_str());
        g_failed = true;
    }
#endif
}

std::uint32_t MakeComposite(SpirvEmitterState& state, std::uint32_t type, std::initializer_list<std::uint32_t> values) {
    const auto id = state.module.AllocateId();
    std::vector<std::uint32_t> elems(values);
    state.module.AddFunction(spv::OpCompositeConstruct, type, id, std::span<const std::uint32_t>(elems));
    return id;
}

}

int main() {
    ValidateModule("spanned_shuffle_core_types", false, [](SpirvEmitterState& state, std::uint32_t lane) {
        const auto cBool = ConstantBool(state, true);
        const auto cU32 = ConstantU32(state, 42u);
        const auto cI32 = ConstantI32(state, -5);
        const auto cF32 = ConstantF32Value(state, 1.5f);

        EmitSubgroupShuffle(state, TypeBool(state), state.module.AllocateId(), cBool, lane);
        EmitSubgroupShuffle(state, TypeU32(state), state.module.AllocateId(), cU32, lane);
        EmitSubgroupShuffle(state, TypeI32(state), state.module.AllocateId(), cI32, lane);
        EmitSubgroupShuffle(state, TypeF32(state), state.module.AllocateId(), cF32, lane);

        const auto u64Vec = ConstantU64(state, 0x1122334455667788ull);
        EmitSubgroupShuffle(state, TypeU64(state), state.module.AllocateId(), u64Vec, lane);

        const auto u32Pair = MakeComposite(state, TypeU32Pair(state), {cU32, ConstantU32(state, 99u)});
        EmitSubgroupShuffle(state, TypeU32Pair(state), state.module.AllocateId(), u32Pair, lane);

        const auto uvec3 = MakeComposite(state, TypeU32Vector(state, 3u), {cU32, cU32, cU32});
        EmitSubgroupShuffle(state, TypeU32Vector(state, 3u), state.module.AllocateId(), uvec3, lane);

        const auto uvec4 = MakeComposite(state, TypeU32Vector(state, 4u), {cU32, cU32, cU32, cU32});
        EmitSubgroupShuffle(state, TypeU32Vector(state, 4u), state.module.AllocateId(), uvec4, lane);

        const auto vec2 = MakeComposite(state, TypeF32Vector(state, 2u), {cF32, cF32});
        EmitSubgroupShuffle(state, TypeF32Vector(state, 2u), state.module.AllocateId(), vec2, lane);

        const auto bvec2 = MakeComposite(state, TypeBoolVector(state, 2u), {cBool, ConstantBool(state, false)});
        EmitSubgroupShuffle(state, TypeBoolVector(state, 2u), state.module.AllocateId(), bvec2, lane);

        const auto ivec3 = MakeComposite(state, TypeI32Vector(state, 3u), {cI32, cI32, cI32});
        EmitSubgroupShuffleInHalf(state, TypeI32Vector(state, 3u), state.module.AllocateId(), ivec3, lane);

        const auto i32Pair = MakeComposite(state, TypeI32Pair(state), {cI32, cI32});
        EmitSubgroupShuffleInHalf(state, TypeI32Pair(state), state.module.AllocateId(), i32Pair, lane);
    });

    ValidateModule("spanned_shuffle_scalar_u64", true, [](SpirvEmitterState& state, std::uint32_t lane) {
        const auto scalarType = TypeScalarU64(state);
        const auto u64Pair = ConstantU64(state, 0x0123456789abcdefull);
        const auto scalarVal = state.module.AllocateId();
        state.module.AddFunction(spv::OpBitcast, scalarType, scalarVal, u64Pair);
        EmitSubgroupShuffle(state, scalarType, state.module.AllocateId(), scalarVal, lane);
    });

    ValidateModule("spanned_shuffle_no_spurious_types", false, [](SpirvEmitterState& state, std::uint32_t lane) {
        EmitSubgroupShuffle(state, TypeU32(state), state.module.AllocateId(), ConstantU32(state, 1u), lane);
        if (state.module.FindType(spv::OpTypeInt, 64u, 0u) != 0u || state.module.FindType(spv::OpTypeFloat, 32u) != 0u) {
            std::fprintf(stderr, "spanned_shuffle_no_spurious_types: unexpected extra types declared\n");
            g_failed = true;
        }
    });

    return g_failed ? EXIT_FAILURE : EXIT_SUCCESS;
}
