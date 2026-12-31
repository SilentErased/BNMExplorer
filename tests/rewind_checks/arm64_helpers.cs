using System.Buffers.Binary;
using System.Numerics;
using System.Reflection;
using Rewind.Analysis;
using Rewind.Analysis.Runtime;
using Rewind.Model;

static class arm64_helpers
{
    static T lookup<T>(Type type, string name) where T : Delegate =>
        type.GetMethod(name, BindingFlags.Static | BindingFlags.NonPublic)!.CreateDelegate<T>();

    public static void verify(Il2CppModel game, byte[] memory)
    {
        var context = new ModelCodeContext(game);
        var code = new CodeIndex(context);
        var helpers = new RuntimeHelpers();
        var shapes = typeof(HelperShapes);
        var forward = lookup<Func<ModelCodeContext, CodeIndex, RuntimeHelpers, ulong, HelperInfo>>(shapes, "array_forwarder");
        var exchange = lookup<Func<ModelCodeContext, ulong, bool>>(shapes, "reference_exchange");
        var init = lookup<Func<ModelCodeContext, FunctionRole, bool>>(shapes, "class_init_return");
        var rethrow = lookup<Func<ModelCodeContext, ulong, IReadOnlyDictionary<ulong, string>, bool>>(shapes, "managed_rethrow");
        var factory = lookup<Func<FunctionCode, bool>>(typeof(RoleRules), "array_exception_factory");
        void check(bool passed, string name)
        {
            if (!passed) throw new Exception("ARM64 helper fixture failed: " + name);
        }
        void put(int offset, params uint[] words)
        {
            foreach (var word in words)
            {
                BinaryPrimitives.WriteUInt32LittleEndian(memory.AsSpan(offset, 4), word);
                offset += 4;
            }
        }
        put(0x40, 0x2a0103e1, 0x1400002f);
        check(forward(context, code, helpers, 0x1040) == null, "unknown array target");
        helpers.Add(0x1100, new HelperInfo(HelperKind.ObjectNew, 1, false, true, "object"));
        check(forward(context, code, helpers, 0x1040) == null, "incompatible alias");
        helpers.Add(0x1100, new HelperInfo(HelperKind.SzArrayNew, 2, false, true, "array"));
        check(forward(context, code, helpers, 0x1040)?.Kind == HelperKind.SzArrayNew, "unsigned array length");
        put(0x40, 0x2a0203e1);
        check(forward(context, code, helpers, 0x1040) == null, "different length register");
        put(0x40, 0x2a0103e1, 0x9400002f);
        check(forward(context, code, helpers, 0x1040) == null, "call with continuation");
        var body = new FunctionCode { Instructions = 8, Names = ["System", "ArrayTypeMismatchException"] };
        check(factory(body), "exception type");
        body.Names.Add("ArgumentException");
        check(!factory(body), "ambiguous exception names");
        put(0x60, 0xaa0003e8, 0xc85ffd00, 0xeb02001f, 0x54000081, 0xc809fd01,
            0x35ffff89, 0x14000002, 0xd5033f5f, 0xd5033bbf, 0xd65f03c0);
        check(exchange(context, 0x1060), "reference compare exchange");
        put(0x74, 0x35ffff69);
        check(!exchange(context, 0x1060), "wrong retry destination");
        put(0x74, 0x35ffff89);
        put(0x70, 0xc809fd02);
        check(!exchange(context, 0x1060), "wrong replacement operand");
        var layout = KlassLayout.For(game.Version, 8);
        var role = new FunctionRole { Sites = 100, Address = 0x1090 };
        role.Traits[BitOperations.TrailingZeroCount((uint)SiteTrait.BehindFlag0)] = 87;
        role.Traits[BitOperations.TrailingZeroCount((uint)SiteTrait.ResultUsed)] = 97;
        role.FlagOffsets[layout.Bitflags] = 87;
        put(0x90, 0xa9bf7bf3, 0xaa0003f3, 0x94000020, 0xb9400260 | (uint)(layout.CctorStarted - 4) << 8,
            0x35000080, 0xaa1303e0, 0xa8c17bf3, 0xd65f03c0);
        check(init(context, role), "class readiness slow path");
        put(0xa8, 0xa8c17bf4);
        check(!init(context, role), "mismatched class register restore");
        put(0xa8, 0xa8c17bf3);
        put(0xa4, 0xaa1403e0);
        check(!init(context, role), "different class on return");
        var imports = new Dictionary<ulong, string> { [0x1180] = "__cxa_allocate_exception", [0x1190] = "__cxa_throw" };
        put(0xb0, 0xf81f0ffe, 0x94000003);
        put(0xc0, 0xa9bf7bf3, 0xaa0003f3, 0x52800100, 0x9400002d, 0xb0000001, 0x91000021, 0xaa1f03e2, 0xf9000013, 0x9400002c);
        BinaryPrimitives.WriteUInt64LittleEndian(memory.AsSpan(0x1008,8), 0x2060);
        System.Text.Encoding.ASCII.GetBytes("22Il2CppExceptionWrapper\0").CopyTo(memory, 0x1060);
        check(rethrow(context, 0x10c0, imports) && rethrow(context, 0x10b0, imports), "typed rethrow and wrapper");
        memory[0x1060] = 0;
        check(!rethrow(context, 0x10c0, imports), "missing exception type");
        memory[0x1060] = (byte)'2';
        imports.Remove(0x1190);
        check(!rethrow(context, 0x10c0, imports), "missing throw import");
        check(!exchange(context, 0x2ffc) && !rethrow(context, 0x2ffc, imports), "truncated input");
    }
}
