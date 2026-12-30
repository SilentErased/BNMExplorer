const vscode = require('vscode');
const assert = require('node:assert/strict');
const http = require('node:http');

async function run() {
    const server = http.createServer((request, response) => {
        const { pathname, searchParams } = new URL(request.url, 'http://localhost');
        const reply = data => response.end(JSON.stringify(data));
        if (pathname.endsWith('/info')) return reply({ ok: true, luabnm: 'editor fixture' });
        if (pathname.endsWith('/poll')) return reply({});
        if (searchParams.get('kind') === 'assembly') return reply({ items: [{ label: 'Assembly-CSharp.dll', detail: 'assembly' }] });
        const assembly = searchParams.get('a');
        if (assembly === 'Assembly-CSharp.dll') return reply({ items: [{ label: 'Game.Player', detail: assembly, assembly }] });
        return reply({ items: [{ label: 'AttrListImpl', detail: 'mscorlib.dll', assembly: 'mscorlib.dll' }] });
    });
    await new Promise(resolve => server.listen(0, '127.0.0.1', resolve));
    const config = vscode.workspace.getConfiguration('luabnm');
    const saved = new Map();
    try {
        for (const [key, value] of Object.entries({ host: '127.0.0.1', port: server.address().port, syncOnSave: false })) {
            saved.set(key, config.inspect(key).workspaceValue);
            await config.update(key, value, vscode.ConfigurationTarget.Workspace);
        }
        await vscode.commands.executeCommand('luabnm.connect');
        const suggest = (doc, point) => vscode.commands.executeCommand('vscode.executeCompletionItemProvider', doc.uri, point);
        for (const language of ['luabnm', 'lua']) {
            const doc = await vscode.workspace.openTextDocument({ language, content: 'find_class("a")' });
            const editor = await vscode.window.showTextDocument(doc);
            const at = new vscode.Position(0, 13);
            editor.selection = new vscode.Selection(at, at);
            const list = await suggest(doc, at);
            const assembly = list.items.find(item => item.label === 'Assembly-CSharp.dll');
            assert(assembly, language + ' has no assembly suggestions');
            assert(assembly.insertText instanceof vscode.SnippetString);
            await editor.insertSnippet(assembly.insertText, assembly.range);
            assert.equal(doc.getText(), 'find_class("", "Assembly-CSharp.dll")');
            assert.equal(editor.selection.active.character, 12);
            const next = await suggest(doc, editor.selection.active);
            assert(next.items.some(item => item.label === 'Game.Player'));
            assert(!next.items.some(item => item.label === 'AttrListImpl'));
            console.log('Editor completion passed for ' + language);
        }
    } finally {
        await vscode.commands.executeCommand('luabnm.disconnect');
        server.close();
        server.closeAllConnections();
        for (const [key, value] of saved) await config.update(key, value, vscode.ConfigurationTarget.Workspace);
    }
}

module.exports = { run };
