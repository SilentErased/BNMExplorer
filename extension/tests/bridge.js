const assert = require('node:assert/strict');
const http = require('node:http');
const module_api = require('node:module');
const { client } = require('../src/client');

let provider;
let commands = {};
let on_save;
let current;
let posts = [];
let requested = [];
const settings = { host: '127.0.0.1', syncOnSave: true, runOnSave: true, pollInterval: 10000 };
class position {
    constructor(line, character) { Object.assign(this, { line, character }); }
    translate(line, character) { return new position(this.line + line, this.character + character); }
}
const vscode = {
    CompletionItemKind: { Module: 1, Class: 2 },
    CompletionList: class { constructor(items, incomplete) { Object.assign(this, { items, incomplete }); } },
    CompletionItem: class { constructor(label, kind) { Object.assign(this, { label, kind }); } },
    SnippetString: class {
        constructor(value = '') { this.value = value; }
        appendTabstop(id) { this.value += '$' + id; return this; }
        appendText(text) { this.value += text; return this; }
    },
    MarkdownString: class {},
    Position: position,
    Range: class { constructor(start, end) { Object.assign(this, { start, end }); } },
    ThemeColor: class {},
    StatusBarAlignment: {},
    commands: { registerCommand(name, callback) { commands[name] = callback; } },
    languages: {
        registerCompletionItemProvider(selector, instance) {
            assert(selector.includes('lua') && selector.includes('luabnm'));
            provider = instance;
        },
        registerHoverProvider() {},
        registerSignatureHelpProvider() {}
    },
    workspace: {
        getConfiguration: () => ({ get: name => settings[name] }),
        getWorkspaceFolder() {},
        findFiles: async () => [],
        fs: { readFile: async () => Buffer.from('print(1)') },
        onDidSaveTextDocument(callback) { on_save = callback; },
        onDidDeleteFiles() {}
    },
    window: {
        createOutputChannel: () => ({ append() {}, show() {} }),
        createStatusBarItem: () => ({ show() {} }),
        showErrorMessage: message => assert.fail(message)
    }
};
const original = module_api._load;
module_api._load = function (name, ...args) {
    return name === 'vscode' ? vscode : original.call(this, name, ...args);
};
const extension = require('../src/extension');
module_api._load = original;
const server = http.createServer((request, response) => {
    const { pathname, searchParams: params } = new URL(request.url, 'http://localhost');
    const reply = data => response.end(JSON.stringify(data));
    if (request.method === 'POST') {
        posts.push(pathname);
        return reply({ ok: true });
    }
    if (pathname === '/bad') return response.end('not json');
    if (pathname.endsWith('/info')) return reply({ ok: true, luabnm: 'fixture' });
    if (pathname.endsWith('/poll')) return reply({});
    requested.push(params);
    if (pathname.endsWith('/members')) return reply({ items: [{ name: 'Play', type: 'System.Void', kind: 'method', params: '' }] });
    const first = params.get('cursor') === '0';
    if (params.get('kind') === 'assembly') {
        if (first) return reply({ items: [{ label: 'Assembly-CSharp.dll' }], has_more: true, next_cursor: '200' });
        return reply({ items: [{ label: 'Late.Assembly.dll' }] });
    }
    if (first) return reply({ items: [], has_more: true, next_cursor: '4096' });
    const assembly = params.get('a') || 'Assembly-CSharp.dll';
    reply({ items: [{ label: 'Game.Player', detail: assembly, assembly }] });
});
async function complete(text, cancelled = false) {
    const [before, after] = text.split('|');
    const lines = before.split('\n');
    const at = new position(lines.length - 1, lines.at(-1).length);
    return provider.provideCompletionItems({
        lineAt: n => ({ text: (before + after).split('\n')[n] }),
        getText: () => before
    }, at, { isCancellationRequested: cancelled });
}
async function run() {
    await new Promise(resolve => server.listen(0, '127.0.0.1', resolve));
    settings.port = server.address().port;
    extension.activate({ subscriptions: [] });
    await commands['luabnm.connect']();
    const result = await complete('find_class("a|")');
    assert(result.incomplete);
    assert.equal(result.items[0].label, 'Assembly-CSharp.dll');
    assert.equal(result.items[0].insertText.value, '$0", "Assembly-CSharp.dll');
    assert.equal(result.items[0].command.command, 'editor.action.triggerSuggest');
    assert.equal(result.items[0].range.start.character, 12);
    assert(result.items.some(item => item.label === 'Game.Player'));
    assert.equal((await complete('find_class("Game.Player", "Lat|")')).items[0].label, 'Late.Assembly.dll');
    const scoped = await complete("find_class ('P|', 'Late.Assembly.dll')");
    assert.deepEqual(scoped.items.map(item => item.detail), ['Late.Assembly.dll']);
    assert.equal(requested.at(-1).get('a'), 'Late.Assembly.dll');
    const method = await complete('find_class("Game.Player", "Late.Assembly.dll"):get_method("Pl|")');
    assert.equal(method.items[0].label, 'Play');
    assert.equal(requested.at(-1).get('class'), 'Game.Player');
    assert.equal(requested.at(-1).get('a'), 'Late.Assembly.dll');
    await complete('local p = find_class("Game.Player", "Second.dll")\np:Pl|');
    assert.equal(requested.at(-1).get('a'), 'Second.dll');
    const variable = await complete('local p = find_class("Game.Player", "Variable.dll")\np:get_method("P|")');
    assert.equal(variable.items[0].label, 'Play');
    assert.equal(requested.at(-1).get('a'), 'Variable.dll');
    await complete('local b = asset_bundle.load_from_file("demo")\nb:|');
    assert.equal(requested.at(-1).get('class'), 'UnityEngine.AssetBundle');
    assert.equal((await complete('find_class("a|")', true)).items.length, 0);
    await assert.rejects(client(settings.host, settings.port).get('/bad'), /Invalid bridge/);
    current = {
        languageId: 'luabnm', isDirty: true, uri: { path: '/test.luab' },
        getText: () => 'print(1)',
        async save() { this.isDirty = false; await on_save(this); return true; }
    };
    vscode.window.activeTextEditor = { document: current };
    await commands['luabnm.run']();
    assert.deepEqual(posts, ['/api/bridge/push', '/api/bridge/run']);
    console.log('Bridge paging, scoped suggestions, inference, HTTP errors and single execution passed');
}
run().catch(error => { console.error(error); process.exitCode = 1; }).finally(() => {
    extension.deactivate();
    server.close();
    server.closeAllConnections();
});
