using System;
using System.Text;

namespace Translator.Core.CodeGen;

public sealed partial class CxxLinearCodeGenerator
{
    // Indirect call sites: upstream #473's IndirectDispatchSite (EmitIndirectDispatch, a function-local static per
    // bctrl/bctr site; runtime/include/guest_abi/dispatch.h) replaced our IndirectCallSiteCache (U3, Dec 13, 2026).
    // The translate command's --no-indirect-call-cache option still emits the plain InvokeIndirectCpu /
    // InvokeIndirectJump calls instead, for comparison builds.

    /// <summary>Process-wide setting, from the command line (Translator.Cli: --no-indirect-call-cache clears it).</summary>
    public static bool IndirectCallCacheEnabled { get; set; } = true;

    /// <summary>Per-thread override of <see cref="IndirectCallCacheEnabled"/>, for the code generation tests.</summary>
    [ThreadStatic]
    internal static bool? IndirectCallCacheOverride;

    private static bool IndirectCallCacheConfigured => IndirectCallCacheOverride ?? IndirectCallCacheEnabled;
}
