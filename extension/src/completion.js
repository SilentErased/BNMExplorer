/*
 * completion.js
 * Suggests assemblies, classes, methods and fields from the connected device.
 */

const vscode = require('vscode');
const { infer_members, infer_chain } = require('./infer');

const class_calls = ['find_class', 'has_class', 'find_objects_of_type', 'dump_class', 'enum_values', 'enum_name', 'make_array', 'new_struct', 'get_builtin_resource'];
const assembly_calls = ['assembly', 'list_classes'];
const method_calls = ['hook_method', 'hook_signature', String.raw`[a-zA-Z_]\w*\s*:\s*patch`];

const keywords = ['and', 'break', 'do', 'else', 'elseif', 'end', 'false', 'for', 'function', 'goto', 'if', 'in', 'local', 'nil', 'not', 'or', 'repeat', 'return', 'then', 'true', 'until', 'while'];
const globals = [
    ['find_class', '(full_name, [assembly])', 'Resolve a managed class'],
    ['has_class', '(full_name, [assembly])', 'True when the class exists'],
    ['find_object', '(name)', 'Find a GameObject by name'],
    ['asset_bundle.load_from_file', '(path, [crc, offset])', 'Load an Android AssetBundle from the device workspace on the Unity main thread'],
    ['AssetBundle.LoadFromFile', '(path, [crc, offset])', 'Load an Android AssetBundle from the device workspace on the Unity main thread'],
    ['find_objects_of_type', '(class)', 'Every live object of a type'],
    ['find_classes', '(text, [path, limit])', 'Search class names'],
    ['find_methods', '(text, [path, limit])', 'Search method names'],
    ['find_fields', '(text, [path, limit])', 'Search field names'],
    ['hook_signature', '(class, method, selector, [assembly])', 'Inspect a hook signature without installing a callback'],
    ['get_hook', '(id)', 'Inspect the hook parameters, state and counters'],
    ['set_hook_callback', '(id, callback)', 'Replace the callback owned by a hook'],
    ['hook_method', '(class, method, selector, callback, [assembly])', 'Hook a managed method'],
    ['unhook_method', '(id)', 'Remove a hook'],
    ['unhook_all_methods', '()', 'Remove every hook'],
    ['hook_original', '(...)', 'Call the original from a hook'],
    ['hook_get_ref', '(index, [field])', 'Read a by-reference argument inside a hook'],
    ['hook_set_ref', '(index, [field], value)', 'Stage a ref or out value inside a hook'],
    ['on_update', '(callback)', 'Run every frame'],
    ['on_game_start', '(callback)', 'Run once the game is ready'],
    ['main_thread', '(callback)', 'Run on the Unity main thread'],
    ['dump_class', '(class)', 'Text dump of a class'],
    ['list_assemblies', '()', 'Loaded assemblies'],
    ['list_classes', '([path, limit])', 'Classes in an assembly'],
    ['enum_values', '(class)', 'Enum members as a table'],
    ['make_array', '(class, [table])', 'Managed array'],
    ['new_struct', '(type, [fields])', 'Value type instance'],
    ['wrap', '(address, [class])', 'Object from a raw address'],
    ['print', '(...)', 'Write to the output'],
    ['vec2', '(x, y)', 'Vector2'], ['vec3', '(x, y, z)', 'Vector3'], ['vec4', '(x, y, z, w)', 'Vector4'],
    ['quat', '(x, y, z, w)', 'Quaternion'], ['color', '(r, g, b, [a])', 'Color'],
    ['ptr', '(address)', 'Pointer value'],
    ['memory.patch', '(address, bytes)', 'Write bytes and keep the original'],
    ['memory.restore', '([address | "all"])', 'Undo patches'],
    ['memory.patches', '()', 'List active patches'],
    ['memory.nop', '(address, length)', 'Fill instructions with NOP'],
    ['memory.read32', '(address)', 'Read a signed 32 bit value'],
    ['memory.write32', '(address, value)', 'Write a 32 bit value']
];

function pick(match) {
    for (let i = 1; i < match.length; ++i) if (match[i] !== undefined) return match[i];
    return '';
}

function line_before(document, position) {
    return document.lineAt(position.line).text.slice(0, position.character);
}

const open_string = '(?:"([^"]*)|\'([^\']*))$';
const closed_string = '(?:"[^"]*"|\'[^\']*\')';

function match_call(prefix, names, before_cursor) {
    const m = new RegExp('\\b(?:' + names.join('|') + ')\\s*\\(' + before_cursor + '\\s*' + open_string).exec(prefix);
    return m ? pick(m) : null;
}

function find_context(prefix) {
    const method = new RegExp('\\b(?:' + method_calls.join('|') + ')\\s*\\(\\s*(?:"([^"]*)"|\'([^\']*)\')\\s*,\\s*' + open_string).exec(prefix);
    if (method) return { kind: 'method', class: method[1] || method[2] || '', typed: method[3] || method[4] || '' };
    const assembly_arg = match_call(prefix, ['find_class', 'has_class'], '\\s*' + closed_string + '\\s*,');
    if (assembly_arg !== null) return { kind: 'assembly', typed: assembly_arg };
    const handle = /\bfind_class\s*\(\s*(["'])([^"']+)\1(?:\s*,\s*(["'])([^"']+)\3)?\s*\)\s*[:.]\s*(get_method|get_field|set_field|get_generic_method)\s*\(\s*["']([^"']*)$/.exec(prefix);
    if (handle) {
        const result = { kind: handle[5].includes('method') ? 'method' : 'field', class: handle[2], typed: handle[6] };
        if (handle[4]) result.assembly = handle[4];
        return result;
    }
    const assembly = match_call(prefix, assembly_calls, '\\s*');
    if (assembly !== null) return { kind: 'assembly', typed: assembly };
    const cls = match_call(prefix, [...class_calls, ...method_calls], '\\s*');
    if (cls !== null) return { kind: 'class', typed: cls };
    return null;
}

function item_kind(kind, detail) {
    if (kind === 'assembly') return vscode.CompletionItemKind.Module;
    if (kind === 'class') return vscode.CompletionItemKind.Class;
    if (kind === 'method') return vscode.CompletionItemKind.Method;
    return /\(/.test(detail || '') ? vscode.CompletionItemKind.Method : vscode.CompletionItemKind.Field;
}

function to_items(kind, rows, replace) {
    return rows.map(row => {
        const item = new vscode.CompletionItem(row.label, item_kind(kind, row.detail));
        item.detail = row.detail;
        item.range = replace;
        const first = /^(Assembly-CSharp)(\.dll)?$/i.test(row.label);
        const game = /^Assembly-CSharp(\.dll)?$/i.test(row.assembly || '');
        item.sortText = (first ? '0' : kind === 'assembly' ? '1' : game ? '2' : '3') + row.label.toLowerCase();
        if (kind === 'class' && row.assembly) item.documentation = new vscode.MarkdownString('Assembly: `' + row.assembly + '`');
        return item;
    });
}

function register_completions(context, get_client, report = () => {}) {
    const selector = ['luabnm', 'lua'];
    let owner;
    const cache = new Map();

    async function cached(key, ttl, request) {
        const api = get_client();
        if (!api) return [];
        if (owner !== api) {
            cache.clear();
            owner = api;
        }
        const hit = cache.get(key);
        if (hit && Date.now() - hit.time < ttl) return hit.rows;
        try {
            const rows = await request(api);
            if (api !== get_client() || !rows) return [];
            if (rows.length) cache.set(key, { time: Date.now(), rows });
            if (cache.size > 120) cache.delete(cache.keys().next().value);
            return rows;
        } catch (error) {
            if (api === get_client()) report('Completion failed: ' + error.message);
            return [];
        }
    }

    function ask(kind, query, assembly, token) {
        return cached(JSON.stringify([kind, query, assembly]), 5000, async api => {
            const params = new URLSearchParams({ kind, q: query, a: assembly || '', limit: '200' });
            const rows = [];
            let cursor = '0';
            do {
                if (token?.isCancellationRequested || get_client() !== api) return null;
                params.set('cursor', cursor);
                const page = await api.get('/api/bridge/complete?' + params, 6000);
                rows.push(...page.items);
                if (!page.has_more || (kind === 'class' && rows.length >= 200)) break;
                const next = String(page.next_cursor);
                if (!/^\d+$/.test(next) || BigInt(next) <= BigInt(cursor)) throw Error('Invalid completion cursor');
                cursor = next;
            } while (true);
            return rows;
        });
    }

    function members_of(name, assembly = '') {
        const params = new URLSearchParams({ class: name, a: assembly || '' });
        return cached('members:' + params, 30000, async api => {
            const data = await api.get('/api/bridge/members?' + params, 6000);
            return data.items;
        });
    }

    async function string_items(inside, prefix, suffix, position, token) {
        const replace = new vscode.Range(position.translate(0, -inside.typed.length), position);
        const query = inside.typed.toLowerCase();
        if (inside.kind === 'assembly') {
            const rows = await ask('assembly', '', '', token);
            return to_items('assembly', rows.filter(row => row.label.toLowerCase().includes(query)), replace);
        }
        if (inside.kind !== 'class') {
            const rows = await members_of(inside.class, inside.assembly);
            const filtered = rows.filter(row => (inside.kind === 'method' ? row.kind === 'method' : row.kind !== 'method') && row.name.toLowerCase().includes(query));
            return to_items(inside.kind, filtered.map(row => ({ label: row.name, detail: (row.kind === 'method' ? '(' + row.params + ') ' : '') + row.type })), replace);
        }
        const quote = prefix[prefix.length - inside.typed.length - 1];
        const scoped = /\b(?:find_class|has_class)\s*\(\s*["'][^"']*$/.test(prefix);
        const tail = suffix.startsWith(quote) ? suffix.slice(1) : suffix;
        const second = scoped && /^\s*,\s*["']([^"']+)["']/.exec(tail);
        const assembly = second ? second[1] : '';
        const choose = scoped && /^\s*(?:\)|$)/.test(tail);
        const [images, classes] = await Promise.all([
            choose ? ask('assembly', '', '', token) : [],
            ask('class', inside.typed, assembly, token)
        ]);
        const options = to_items('assembly', images.filter(row => row.label.toLowerCase().includes(query)), replace);
        for (const item of options) {
            const name = item.label.replaceAll('\\', '\\\\').replaceAll(quote, '\\' + quote);
            item.detail = 'Choose a class in ' + item.label;
            item.insertText = new vscode.SnippetString().appendTabstop(0).appendText(quote + ', ' + quote + name + (suffix.startsWith(quote) ? '' : quote));
            item.command = { command: 'editor.action.triggerSuggest', title: 'Choose class' };
        }
        return options.concat(to_items('class', classes, replace));
    }

    function member_items(found, position) {
        return found.items.map(row => {
            const method = row.kind === 'method' || row.kind === 'sugar';
            const item = new vscode.CompletionItem(row.name, method ? vscode.CompletionItemKind.Method : row.kind === 'property' ? vscode.CompletionItemKind.Property : vscode.CompletionItemKind.Field);
            item.detail = (method && row.params !== undefined ? '(' + row.params + ') ' : '') + (row.type ? ': ' + row.type : '') + (row.static ? '  static' : '');
            item.range = new vscode.Range(position.translate(0, -found.start), position);
            item.sortText = (row.kind === 'sugar' ? '2' : '1') + row.name.toLowerCase();
            return item;
        });
    }

    const provider = {
        async provideCompletionItems(document, position, token) {
            const prefix = line_before(document, position);
            const before = document.getText(new vscode.Range(new vscode.Position(Math.max(0, position.line - 400), 0), position));
            let inside = find_context(prefix);
            if (!inside) {
                const handle = /\b([\w]+)\s*[:.]\s*(get_method|get_field|set_field|get_generic_method)\s*\(\s*["']([^"']*)$/.exec(prefix);
                if (handle) {
                    const type = await infer_chain(handle[1], before.slice(0, before.length - prefix.length), members_of, 0);
                    if (type && !type.array) inside = { kind: handle[2].includes('method') ? 'method' : 'field', class: type.name, assembly: type.assembly, typed: handle[3] };
                }
            }
            if (inside) {
                const suffix = document.lineAt(position.line).text.slice(position.character);
                const items = await string_items(inside, prefix, suffix, position, token);
                return new vscode.CompletionList(token?.isCancellationRequested ? [] : items, true);
            }
            const found = await infer_members(before, members_of).catch(() => null);
            if (found && found.items.length) return member_items(found, position);
            const word = document.getWordRangeAtPosition(position, /[A-Za-z_][A-Za-z0-9_.]*/);
            const typed = word ? document.getText(word).toLowerCase() : '';
            const out = [];
            for (const [name, signature, detail] of globals) {
                if (typed && !name.toLowerCase().startsWith(typed)) continue;
                const item = new vscode.CompletionItem(name, vscode.CompletionItemKind.Function);
                item.detail = name + signature;
                item.documentation = detail;
                item.insertText = new vscode.SnippetString(name + '($0)');
                if (word) item.range = word;
                out.push(item);
            }
            for (const name of keywords) if (!typed || name.startsWith(typed)) out.push(new vscode.CompletionItem(name, vscode.CompletionItemKind.Keyword));
            return out;
        }
    };

    const hover = {
        provideHover(document, position) {
            const range = document.getWordRangeAtPosition(position, /[A-Za-z_][A-Za-z0-9_.]*/);
            if (!range) return null;
            const word = document.getText(range);
            const found = globals.find(entry => entry[0] === word);
            if (!found) return null;
            return new vscode.Hover(new vscode.MarkdownString('```lua\n' + found[0] + found[1] + '\n```\n' + found[2]));
        }
    };

    const signature = {
        provideSignatureHelp(document, position) {
            const prefix = line_before(document, position);
            const open = prefix.lastIndexOf('(');
            if (open < 0) return null;
            const name = /([A-Za-z_][A-Za-z0-9_.]*)\s*$/.exec(prefix.slice(0, open));
            const found = name && globals.find(entry => entry[0] === name[1]);
            if (!found) return null;
            const help = new vscode.SignatureHelp();
            const info = new vscode.SignatureInformation(found[0] + found[1], found[2]);
            const params = found[1].replace(/^\(|\)$/g, '').split(',').map(p => p.trim()).filter(Boolean);
            info.parameters = params.map(p => new vscode.ParameterInformation(p));
            help.signatures = [info];
            help.activeSignature = 0;
            help.activeParameter = Math.min(prefix.slice(open + 1).split(',').length - 1, Math.max(0, params.length - 1));
            return help;
        }
    };

    context.subscriptions.push(
        vscode.languages.registerCompletionItemProvider(selector, provider, '"', "'", '.', ':', ','),
        vscode.languages.registerHoverProvider(selector, hover),
        vscode.languages.registerSignatureHelpProvider(selector, signature, '(', ',')
    );
}

module.exports = { register_completions, find_context };
