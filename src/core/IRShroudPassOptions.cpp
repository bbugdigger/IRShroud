#include <passes/MBASub.hpp>
#include <passes/SimpleIndirectBranch.h>
#include <passes/BasicBlockSplitter.h>
#include <passes/ControlFlowFlattening.h>
#include <passes/JunkCodeInsertion.h>
#include <passes/BogusControlFlow.h>
#include <passes/BreakControlFlow.h>
#include <passes/IndirectCall.h>
#include <passes/OpaqueConstants.h>
#include <passes/FunctionOutline.h>
#include <passes/MergeFunctions.h>
#include <passes/JumpObfuscation.h>
#include <passes/CallingConvObfuscation.h>
#include <core/IRShroudPassOptions.h>

std::vector<IRShroudFunctionPass> irshroud_passes = {
    MBASub::pass_info,
    SimpleIndirectBranch::pass_info,
    BasicBlockSplitter::pass_info,
    ControlFlowFlattening::pass_info,
    JunkCodeInsertion::pass_info,
    BogusControlFlow::pass_info,
    BreakControlFlow::pass_info,
    IndirectCall::pass_info,
    OpaqueConstants::pass_info,
    FunctionOutline::pass_info,
    MergeFunctions::pass_info,
    JumpObfuscation::pass_info,
    CallingConvObfuscation::pass_info,
};

IRShroudAnnotationArgs::IRShroudAnnotationArgs(std::vector<int> args)
    : m_Args(args), m_Index(0)
{
}

int IRShroudAnnotationArgs::Next()
{
    if (m_Index < m_Args.size())
        return m_Args[m_Index++];
    return 0;
}

int IRShroudAnnotationArgs::NextOrDefault(int default_value)
{
    if (m_Index < m_Args.size())
        return m_Args[m_Index++];
    return default_value;
}
