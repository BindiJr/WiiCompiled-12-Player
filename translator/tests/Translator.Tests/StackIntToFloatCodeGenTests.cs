using System;
using System.Collections.Generic;
using Translator.Core.Analysis.Representation;
using Translator.Core.Analysis.Ssa;
using Translator.Core.CodeGen;
using Translator.Core.Ir;
using Translator.Core.Representation;
using Xunit;

namespace Translator.Tests;

/// <summary>
/// PowerPC's int-to-float idiom stores the integer as a word next to 0x43300000 and reads the slot back with
/// <c>lfd</c>. A host CPU cannot forward a 4-byte store into an 8-byte load, so an <c>lfd</c> of a stack slot
/// that a word store in the same block wrote half of reads the slot as two words
/// (<c>FlatReadFloat64Split*</c>, the same bytes). Every other 8-byte stack load keeps the one-load helper.
/// </summary>
public class StackIntToFloatCodeGenTests
{
    private static string Emit(params IrInstruction[] instructions)
    {
        var function = new IrFunction("stack_int_to_float", "entry",
            new[] { new IrBasicBlock("entry", instructions) });
        var types = new RepresentationEnvironment(new Dictionary<string, ValueRepresentation>
        {
            ["r0"] = ValueRepresentation.UInt32,
            ["r1"] = ValueRepresentation.UInt32,
            ["r3"] = ValueRepresentation.UInt32,
            ["f1"] = ValueRepresentation.Float64,
            ["f2"] = ValueRepresentation.Float64,
            ["f8"] = ValueRepresentation.Float64
        });
        return new CxxLinearCodeGenerator().Emit(
            0x80001000u,
            new SsaTransformer().Convert(function),
            new FunctionAbiClassification(function.Name, ValueRepresentation.Void),
            types);
    }

    [Fact]
    public void TheIdiomsLowWordStoreSplitsTheDoubleLoad()
    {
        var code = Emit(
            new IrStore(new IrAddress("r1", 60), IrValue.Register("r3"), 4),
            new IrLoad("f1", new IrAddress("r1", 56), 8),
            new IrBinary("f1", IrValue.Register("f1"), IrValue.Register("f8"), "sub"),
            new IrStore(new IrAddress("r3", 0), IrValue.Register("f1"), 8),
            new IrReturn(null));

        Assert.Contains("MemoryInline::FlatWriteRam32D<60>(r1, r3);", code, StringComparison.Ordinal);
        Assert.Contains("f1.d = MemoryInline::FlatReadFloat64SplitD<56>(r1);", code, StringComparison.Ordinal);
        Assert.DoesNotContain("FlatReadFloat64D<56>", code, StringComparison.Ordinal);
    }

    [Fact]
    public void AHighWordStoreSplitsTheDoubleLoadToo()
    {
        var code = Emit(
            new IrStore(new IrAddress("r1", 56), IrValue.Register("r0"), 4),
            new IrLoad("f1", new IrAddress("r1", 56), 8),
            new IrStore(new IrAddress("r3", 0), IrValue.Register("f1"), 8),
            new IrReturn(null));

        Assert.Contains("f1.d = MemoryInline::FlatReadFloat64SplitD<56>(r1);", code, StringComparison.Ordinal);
    }

    [Fact]
    public void DoubleLoadsWithoutAWordStoreKeepOneLoad()
    {
        var code = Emit(
            // A word store to another slot, a doubleword store to this one, and a word store after the load.
            new IrStore(new IrAddress("r1", 68), IrValue.Register("r3"), 4),
            new IrStore(new IrAddress("r1", 56), IrValue.Register("f8"), 8),
            new IrLoad("f1", new IrAddress("r1", 56), 8),
            new IrLoad("f2", new IrAddress("r1", 72), 8),
            new IrStore(new IrAddress("r1", 76), IrValue.Register("r3"), 4),
            new IrStore(new IrAddress("r3", 0), IrValue.Register("f1"), 8),
            new IrStore(new IrAddress("r3", 8), IrValue.Register("f2"), 8),
            new IrReturn(null));

        Assert.Contains("f1.d = MemoryInline::FlatReadFloat64D<56>(r1);", code, StringComparison.Ordinal);
        Assert.Contains("f2.d = MemoryInline::FlatReadFloat64D<72>(r1);", code, StringComparison.Ordinal);
        Assert.DoesNotContain("FlatReadFloat64Split", code, StringComparison.Ordinal);
    }

    [Fact]
    public void AWordStoreThroughAnotherBaseDoesNotSplit()
    {
        var code = Emit(
            new IrStore(new IrAddress("r3", 60), IrValue.Register("r0"), 4),
            new IrLoad("f1", new IrAddress("r1", 56), 8),
            new IrStore(new IrAddress("r3", 0), IrValue.Register("f1"), 8),
            new IrReturn(null));

        Assert.Contains("f1.d = MemoryInline::FlatReadFloat64D<56>(r1);", code, StringComparison.Ordinal);
    }
}
