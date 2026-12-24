using System.Globalization;
using System.Security.Cryptography;
using System.Text;
using ICSharpCode.Decompiler.CSharp.Syntax;
using Rewind.Model;

namespace Rewind.Output;

/// <summary>
/// Gives every name that is no C# identifier a legal one in the C# source (--sanitize-names).
///
/// Metadata may name things in ways C# cannot write: the names the C# compiler makes up for what it generates
/// ("&lt;&gt;1__state", "&lt;Count&gt;k__BackingField", "&lt;Start&gt;b__4_0"), and whatever a tool that renames a game's
/// members chose to call them. Source with such names reads but does not compile. With this on, each such name
/// is written as a legal one:
///
/// - a name the compiler made keeps what it says: the part in angle brackets comes first, the rest follows
///   ("&lt;interval&gt;5__2" is "interval__5__2", "&lt;&gt;1__state" is "__1__state");
/// - an accessor keeps its prefix ("get_" and the property's new name);
/// - a name that is mostly legal keeps its legal parts, with "_" where the others were;
/// - anything else becomes a placeholder: what it names ("Type_", "Method_", "field_", ...) and ten hexadecimal
///   digits of a hash of the name.
///
/// The new name depends on the old name alone, never on where it is used or on what else there is: the same name
/// gets the same new name in every file, in every run and in every version of a game that keeps the name, so
/// everything that goes by name in C# still does (an override and what it overrides, an interface's method and its
/// implementation, a property and its accessors). Two names never get the same new name, and no new name is one
/// that is in use already. Names that are legal are left alone.
///
/// Only the source is written this way. The rebuilt assemblies keep the names the metadata has, and so does
/// everything in the game's data that goes by name (serialized fields, methods called by name).
/// </summary>
public sealed class NameSanitizer
{
    private enum Kind { Type, Method, Property, Event, Field, Parameter, TypeParameter, Namespace, Other }

    private static readonly string[] Prefixes = ["Type_", "Method_", "Property_", "Event_", "field_", "param_", "T_", "Ns_", "id_"];
    private static readonly string[] Accessors = ["get_", "set_", "add_", "remove_", "raise_"];

    private readonly Dictionary<string, Kind> _kinds = new(StringComparer.Ordinal);
    private readonly Dictionary<string, string> _chosen = new(StringComparer.Ordinal);
    private readonly HashSet<string> _taken = new(StringComparer.Ordinal);
    private readonly SortedDictionary<string, string> _written = new(StringComparer.Ordinal);
    private readonly object _gate = new();

    public NameSanitizer(Il2CppModel model)
    {
        foreach (TypeDef type in model.Types)
        {
            Note(type.Name, Kind.Type);
            foreach (string part in type.Namespace.Split('.', StringSplitOptions.RemoveEmptyEntries)) Note(part, Kind.Namespace);
            foreach (GenericParam p in type.GenericParameters) Note(p.Name, Kind.TypeParameter);
            foreach (FieldDef f in type.Fields) Note(f.Name, Kind.Field);
            foreach (PropertyDef p in type.Properties) Note(p.Name, Kind.Property);
            foreach (EventDef e in type.Events) Note(e.Name, Kind.Event);
            foreach (MethodDef m in type.Methods)
            {
                Note(m.Name, Kind.Method);
                foreach (GenericParam p in m.GenericParameters) Note(p.Name, Kind.TypeParameter);
                foreach (ParamDef p in m.Parameters) Note(p.Name, Kind.Parameter);
            }
        }
        // Every legal name is spoken for; then the others in a fixed order, so that the rare name whose first
        // choice is taken gets the same second choice every time.
        foreach (string name in _kinds.Keys)
            if (IsLegal(name))
                _taken.Add(name);
        foreach (string name in _kinds.Keys.Where(n => !IsLegal(n)).OrderBy(n => n, StringComparer.Ordinal))
            Choose(name);
    }

    /// <summary>How many names were written differently from what the metadata has.</summary>
    public int Written
    {
        get
        {
            lock (_gate) return _written.Count;
        }
    }

    private void Note(string name, Kind kind)
    {
        // ("List`1" is written "List".)
        int arity = name.IndexOf('`');
        if (arity > 0) name = name[..arity];
        if (name.Length == 0) return;
        if (!_kinds.TryGetValue(name, out Kind known) || kind < known) _kinds[name] = kind;
    }

    /// <summary>Whether C# can write the name as an identifier (a keyword counts: it is written with "@").</summary>
    public static bool IsLegal(string name)
    {
        if (name.Length == 0) return false;
        for (int i = 0; i < name.Length; i++)
        {
            char c = name[i];
            if (c == '_') continue;
            UnicodeCategory category = char.GetUnicodeCategory(c);
            bool letter = category is UnicodeCategory.UppercaseLetter or UnicodeCategory.LowercaseLetter or UnicodeCategory.TitlecaseLetter
                or UnicodeCategory.ModifierLetter or UnicodeCategory.OtherLetter or UnicodeCategory.LetterNumber;
            if (letter) continue;
            bool part = category is UnicodeCategory.DecimalDigitNumber or UnicodeCategory.ConnectorPunctuation or UnicodeCategory.NonSpacingMark
                or UnicodeCategory.SpacingCombiningMark or UnicodeCategory.Format;
            if (i == 0 || !part) return false;
        }
        return true;
    }

    /// <summary>The name as the source is to have it: itself when it is legal, its one legal stand-in otherwise.</summary>
    public string Map(string name)
    {
        // (A constructor called as a method on an object is written with its metadata name: nothing C# has a name for.)
        if (name.Length == 0 || IsLegal(name) || name is ".ctor" or ".cctor") return name;
        lock (_gate) return _chosen.TryGetValue(name, out string? chosen) ? chosen : Choose(name);
    }

    /// <summary>Renames every identifier of the tree that is no C# identifier.</summary>
    public void Apply(AstNode tree)
    {
        foreach (Identifier identifier in tree.DescendantsAndSelf.OfType<Identifier>())
        {
            string name = identifier.Name;
            string mapped = Map(name);
            if (ReferenceEquals(mapped, name) || mapped == name) continue;
            identifier.Name = mapped;
            lock (_gate) _written[name] = mapped;
        }
    }

    /// <summary>The names written differently, one per line: the metadata's name, a tab, the name in the source.</summary>
    public void WriteMap(string path)
    {
        var text = new StringBuilder("original\tsanitized\n");
        lock (_gate)
            foreach (var (original, sanitized) in _written)
                text.Append(Visible(original)).Append('\t').Append(sanitized).Append('\n');
        File.WriteAllText(path, text.ToString());
    }

    /// <summary>A name as one line of a table: control characters and tabs written as escapes.</summary>
    private static string Visible(string name)
    {
        var sb = new StringBuilder(name.Length);
        foreach (char c in name)
        {
            if (c == '\\') sb.Append("\\\\");
            else if (c < ' ' || char.IsControl(c) || char.IsSurrogate(c)) sb.Append("\\u").Append(((int)c).ToString("X4", CultureInfo.InvariantCulture));
            else sb.Append(c);
        }
        return sb.ToString();
    }

    private string Choose(string name)
    {
        string candidate = Shaped(name) ?? Placeholder(name, 10);
        // Taken already (two names that differ only in characters C# has no use for, a hash that falls on another):
        // told apart by more of the name's own hash.
        for (int digits = 6; _taken.Contains(candidate); digits += 4)
            candidate = (Shaped(name) is { } shaped ? shaped + "_" : Prefixes[(int)KindOf(name)]) + Hash(name, Math.Min(digits + 6, 64));
        _taken.Add(candidate);
        _chosen[name] = candidate;
        return candidate;
    }

    private Kind KindOf(string name) => _kinds.TryGetValue(name, out Kind kind) ? kind : Kind.Other;

    private string Placeholder(string name, int digits) => Prefixes[(int)KindOf(name)] + Hash(name, digits);

    private static string Hash(string name, int digits)
    {
        byte[] hash = SHA256.HashData(Encoding.UTF8.GetBytes(name));
        return Convert.ToHexString(hash).ToLowerInvariant()[..digits];
    }

    /// <summary>The legal name that keeps what the name says, where it says something; null where a placeholder is all there is.</summary>
    private string? Shaped(string name)
    {
        // An accessor: its prefix and the new name of what it accesses.
        foreach (string prefix in Accessors)
            if (name.StartsWith(prefix, StringComparison.Ordinal) && name.Length > prefix.Length)
            {
                string rest = name[prefix.Length..];
                return prefix + MapInner(rest);
            }

        // A name the compiler made: "<hint>rest". The hint (a method's, a variable's name) first, then the rest.
        if (name[0] == '<')
        {
            int depth = 0, close = -1;
            for (int i = 0; i < name.Length && close < 0; i++)
            {
                if (name[i] == '<') depth++;
                else if (name[i] == '>' && --depth == 0) close = i;
            }
            if (close > 0 && close < name.Length - 1)
            {
                string hint = name[1..close];
                string rest = Scrub(name[(close + 1)..]);
                string shaped = (hint.Length == 0 ? "" : MapInner(hint)) + "__" + rest;
                return IsLegal(shaped) ? shaped : null;
            }
        }

        // Mostly legal: the legal parts, with "_" where the rest was.
        int legal = 0;
        foreach (char c in name)
            if (c == '_' || char.IsLetterOrDigit(c))
                legal++;
        if (legal >= 2 && legal * 2 >= name.Length)
        {
            string scrubbed = Scrub(name);
            if (char.IsDigit(scrubbed[0])) scrubbed = "_" + scrubbed;
            return IsLegal(scrubbed) ? scrubbed : null;
        }
        return null;
    }

    /// <summary>A name inside another (an accessor's property, the hint of a compiler-made name): itself when legal, its stand-in otherwise.</summary>
    private string MapInner(string name) =>
        IsLegal(name) ? name : _chosen.TryGetValue(name, out string? chosen) ? chosen : Choose(name);

    /// <summary>Every run of characters an identifier cannot have, as one "_".</summary>
    private static string Scrub(string text)
    {
        var sb = new StringBuilder(text.Length);
        bool gap = false;
        foreach (char c in text)
        {
            if (c == '_' || char.IsLetterOrDigit(c))
            {
                sb.Append(c);
                gap = false;
            }
            else if (!gap)
            {
                sb.Append('_');
                gap = true;
            }
        }
        return sb.ToString();
    }
}
