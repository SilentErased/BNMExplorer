using Mono.Cecil;
using Mono.Cecil.Cil;

namespace Rewind.Output;

public static class BodyShardMerge
{
    public static void merge(string target_path, IEnumerable<(Stream assembly, int[] tokens)> shards, Action? progress = null)
    {
        using var resolver = new DefaultAssemblyResolver();
        resolver.AddSearchDirectory(Path.GetDirectoryName(target_path)!);
        using var target = AssemblyDefinition.ReadAssembly(target_path, new ReaderParameters { InMemory = true, ReadingMode = ReadingMode.Deferred, AssemblyResolver = resolver });
        var seen = new HashSet<int>();
        foreach (var (stream, tokens) in shards)
        {
            using var source = AssemblyDefinition.ReadAssembly(stream, new ReaderParameters { InMemory = true, ReadingMode = ReadingMode.Deferred, AssemblyResolver = resolver });
            if (source.Name.FullName != target.Name.FullName) throw new InvalidDataException("Shard assembly identity mismatch");
            foreach (int token in tokens)
            {
                if (!seen.Add(token)) throw new InvalidDataException("Duplicate recovered method");
                if (source.MainModule.LookupToken(token) is not MethodDefinition from ||
                    target.MainModule.LookupToken(token) is not MethodDefinition to ||
                    !from.HasBody || from.FullName != to.FullName || !to.HasBody)
                    throw new InvalidDataException("Shard method token mismatch");
                new body_copy(from, to).copy();
                progress?.Invoke();
            }
        }
        string temporary = target_path + ".merge";
        try
        {
            target.Write(temporary, new WriterParameters { DeterministicMvid = true, Timestamp = 0 });
            File.Move(temporary, target_path, true);
        }
        finally { if (File.Exists(temporary)) File.Delete(temporary); }
    }

    private sealed class body_copy(MethodDefinition from, MethodDefinition to)
    {
        private readonly ModuleDefinition module = to.Module;
        private readonly Dictionary<GenericParameter, GenericParameter> generics = [];

        private T definition<T>(IMetadataTokenProvider value, Func<T, string> name, string expected) where T : class, IMetadataTokenProvider
        {
            if (module.LookupToken(value.MetadataToken) is not T found || name(found) != expected)
                throw new InvalidDataException("Shard metadata mismatch: " + expected);
            return found;
        }

        private TypeReference type(TypeReference value)
        {
            switch (value)
            {
                case GenericParameter gp:
                    if (generics.TryGetValue(gp, out var mapped)) return mapped;
                    if (gp.Owner is MethodDefinition method && method.Module == from.Module)
                        return definition<MethodDefinition>(method, m => m.FullName, method.FullName).GenericParameters[gp.Position];
                    if (gp.Owner is TypeDefinition owner && owner.Module == from.Module)
                        return definition<TypeDefinition>(owner, t => t.FullName, owner.FullName).GenericParameters[gp.Position];
                    if (gp.Owner is TypeReference owner_ref)
                        return type(owner_ref.GetElementType()).GenericParameters[gp.Position];
                    throw new InvalidDataException("Unmapped shard generic parameter: " + gp.FullName);
                case GenericInstanceType instance:
                    var generic = new GenericInstanceType(type(instance.ElementType));
                    foreach (var argument in instance.GenericArguments) generic.GenericArguments.Add(type(argument));
                    return generic;
                case ArrayType array:
                    if (array.IsVector) return new ArrayType(type(array.ElementType));
                    var shaped = new ArrayType(type(array.ElementType), array.Rank);
                    for (int i = 0; i < array.Dimensions.Count; i++) shaped.Dimensions[i] = array.Dimensions[i];
                    return shaped;
                case ByReferenceType reference: return new ByReferenceType(type(reference.ElementType));
                case PointerType pointer: return new PointerType(type(pointer.ElementType));
                case PinnedType pinned: return new PinnedType(type(pinned.ElementType));
                case SentinelType sentinel: return new SentinelType(type(sentinel.ElementType));
                case RequiredModifierType required: return new RequiredModifierType(type(required.ModifierType), type(required.ElementType));
                case OptionalModifierType optional: return new OptionalModifierType(type(optional.ModifierType), type(optional.ElementType));
                case FunctionPointerType function:
                    var signature = new FunctionPointerType
                    {
                        HasThis = function.HasThis, ExplicitThis = function.ExplicitThis,
                        CallingConvention = function.CallingConvention, ReturnType = type(function.ReturnType)
                    };
                    foreach (var parameter in function.Parameters) signature.Parameters.Add(new ParameterDefinition(type(parameter.ParameterType)));
                    return signature;
                case TypeDefinition own when own.Module == from.Module:
                    return definition<TypeDefinition>(own, t => t.FullName, own.FullName);
                default:
                    return module.ImportReference(value, to);
            }
        }

        private MethodReference method_ref(MethodReference value)
        {
            if (value is MethodDefinition own && own.Module == from.Module)
                return definition<MethodDefinition>(own, m => m.FullName, own.FullName);
            if (value is GenericInstanceMethod instance)
            {
                var result = new GenericInstanceMethod(method_ref(instance.ElementMethod));
                foreach (var argument in instance.GenericArguments) result.GenericArguments.Add(type(argument));
                return result;
            }
            var reference = new MethodReference(value.Name, module.TypeSystem.Void, type(value.DeclaringType))
            {
                HasThis = value.HasThis, ExplicitThis = value.ExplicitThis, CallingConvention = value.CallingConvention
            };
            foreach (var parameter in value.GenericParameters)
            {
                var mapped = new GenericParameter(parameter.Name, reference);
                reference.GenericParameters.Add(mapped);
                generics.Add(parameter, mapped);
            }
            try
            {
                reference.ReturnType = type(value.ReturnType);
                foreach (var parameter in value.Parameters)
                    reference.Parameters.Add(new ParameterDefinition(type(parameter.ParameterType)));
                return reference;
            }
            finally { foreach (var parameter in value.GenericParameters) generics.Remove(parameter); }
        }

        private FieldReference field_ref(FieldReference value)
        {
            if (value is FieldDefinition own && own.Module == from.Module)
                return definition<FieldDefinition>(own, f => f.FullName, own.FullName);
            return new FieldReference(value.Name, type(value.FieldType), type(value.DeclaringType));
        }

        private CallSite call_site(CallSite value)
        {
            var result = new CallSite(type(value.ReturnType))
            {
                CallingConvention = value.CallingConvention, ExplicitThis = value.ExplicitThis, HasThis = value.HasThis
            };
            foreach (var parameter in value.Parameters) result.Parameters.Add(new ParameterDefinition(type(parameter.ParameterType)));
            return result;
        }

        public void copy()
        {
            for (int i = 0; i < from.GenericParameters.Count; i++) generics.Add(from.GenericParameters[i], to.GenericParameters[i]);
            var source = from.Body;
            var target = new MethodBody(to) { InitLocals = source.InitLocals, MaxStackSize = source.MaxStackSize };
            foreach (var variable in source.Variables) target.Variables.Add(new VariableDefinition(type(variable.VariableType)));
            var instructions = new Dictionary<Instruction, Instruction>();
            foreach (var item in source.Instructions)
            {
                var clone = Instruction.Create(OpCodes.Nop);
                clone.OpCode = item.OpCode;
                instructions.Add(item, clone);
                target.Instructions.Add(clone);
            }
            foreach (var item in source.Instructions)
            {
                instructions[item].Operand = item.Operand switch
                {
                    null => null,
                    Instruction branch => instructions[branch],
                    Instruction[] branches => branches.Select(b => instructions[b]).ToArray(),
                    VariableDefinition variable => target.Variables[variable.Index],
                    ParameterDefinition parameter => parameter.Index < 0 ? target.ThisParameter : to.Parameters[parameter.Index],
                    TypeReference reference => type(reference),
                    MethodReference reference => method_ref(reference),
                    FieldReference reference => field_ref(reference),
                    CallSite call => call_site(call),
                    string or byte or sbyte or int or long or float or double => item.Operand,
                    _ => throw new InvalidDataException("Unsupported shard IL operand: " + item.Operand.GetType().Name)
                };
            }
            Instruction? label(Instruction? instruction) => instruction == null ? null : instructions[instruction];
            foreach (var handler in source.ExceptionHandlers)
                target.ExceptionHandlers.Add(new ExceptionHandler(handler.HandlerType)
                {
                    TryStart = label(handler.TryStart), TryEnd = label(handler.TryEnd),
                    HandlerStart = label(handler.HandlerStart), HandlerEnd = label(handler.HandlerEnd),
                    FilterStart = label(handler.FilterStart), CatchType = handler.CatchType == null ? null : type(handler.CatchType)
                });
            to.Body = target;
        }
    }
}
