using ICSharpCode.Decompiler.Metadata;

namespace Rewind.Output;

internal sealed class BrowserAssemblyResolver : UniversalAssemblyResolver, IAssemblyResolver
{
    public BrowserAssemblyResolver(string assembly_path, string target_framework) : base(assembly_path, false, target_framework) { }

    Task<MetadataFile?> IAssemblyResolver.ResolveAsync(IAssemblyReference reference) => Task.FromResult(Resolve(reference));
    Task<MetadataFile?> IAssemblyResolver.ResolveModuleAsync(MetadataFile module, string name) => Task.FromResult(ResolveModule(module, name));
}
