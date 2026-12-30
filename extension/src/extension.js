/*
 * extension.js
 * Connects VS Code to a BNM Explorer device and mirrors LuaBNM scripts to it.
 */

const vscode = require('vscode');
const { client } = require('./client');
const { register_completions } = require('./completion');

const state = { client: null, channel: null, status: null, poll: null, mirrored: new Set(), saving: new WeakSet(), generation: 0, retry: false };

function config() {
    return vscode.workspace.getConfiguration('luabnm');
}

function is_script(document) {
    return document.languageId === 'luabnm' || /\.luab?$/i.test(document.fileName);
}

function relative_path(uri) {
    const folder = vscode.workspace.getWorkspaceFolder(uri);
    return folder ? vscode.workspace.asRelativePath(uri, false).replace(/\\/g, '/') : uri.path.split('/').pop();
}

function set_status(text, tooltip, connected) {
    state.status.text = (connected ? '$(plug) ' : '$(debug-disconnect) ') + text;
    state.status.tooltip = tooltip;
    state.status.backgroundColor = connected ? undefined : new vscode.ThemeColor('statusBarItem.warningBackground');
}

function print(text) {
    if (text) state.channel.append(text.endsWith('\n') ? text : text + '\n');
}

function require_client() {
    if (!state.client) vscode.window.showWarningMessage('LuaBNM is not connected. Run "LuaBNM: Connect to device".');
    return state.client;
}

async function connect() {
    const generation = ++state.generation;
    let host = config().get('host');
    if (!host || state.client || state.retry) {
        host = await vscode.window.showInputBox({
            title: 'Headset address',
            value: host || '',
            prompt: 'IP address of the device running BNM Explorer, for example 192.168.1.42',
            validateInput: value => /^[\w.\-:\[\]]+$/.test(value.trim()) ? undefined : 'Enter an IP address or host name'
        });
        if (!host) return;
        await config().update('host', host.trim(), vscode.workspace.workspaceFolders?.length ? vscode.ConfigurationTarget.Workspace : vscode.ConfigurationTarget.Global);
    }
    const next = client(host.trim(), config().get('port'));
    try {
        const info = await next.get('/api/bridge/info');
        if (generation !== state.generation) return;
        if (!info.ok || !info.luabnm) throw Error('This address does not serve the LuaBNM bridge');
        state.mirrored.clear();
        state.client = next;
        state.retry = false;
        set_status(host.trim(), 'LuaBNM ' + info.luabnm + ' on ' + host.trim(), true);
        print('Connected to ' + host.trim() + ' (LuaBNM ' + info.luabnm + ')');
        start_poll();
        if (config().get('syncOnSave')) await sync_workspace(true).catch(error => print('Sync failed: ' + error.message));
    } catch (error) {
        if (generation !== state.generation) return;
        state.retry = true;
        disconnect();
        vscode.window.showErrorMessage('LuaBNM cannot reach ' + host + ': ' + error.message + '. Check that the headset is on the same network and BNM Explorer is running.');
    }
}

function disconnect() {
    ++state.generation;
    state.mirrored.clear();
    clearTimeout(state.poll);
    state.poll = null;
    state.client = null;
    set_status('offline', 'Not connected', false);
    print('Disconnected');
}

function start_poll() {
    const api = state.client;
    clearTimeout(state.poll);
    const tick = async () => {
        if (state.client !== api) return;
        try {
            const data = await api.get('/api/bridge/poll');
            if (state.client !== api) return;
            print(data.output);
        } catch (error) {
            if (state.client !== api) return;
            print('Connection lost: ' + error.message);
            disconnect();
            return;
        }
        state.poll = setTimeout(tick, Math.max(100, config().get('pollInterval')));
    };
    state.poll = setTimeout(tick, 100);
}

async function push(uri) {
    const api = state.client;
    if (!api) return false;
    const bytes = await vscode.workspace.fs.readFile(uri);
    const path = relative_path(uri);
    if (api !== state.client) return false;
    await api.post('/api/bridge/push', { path, content: Buffer.from(bytes).toString('utf8') });
    if (state.client !== api) return false;
    state.mirrored.add(path);
    return true;
}

async function sync_workspace(quiet) {
    const api = require_client();
    if (!api) return;
    const files = await vscode.workspace.findFiles(config().get('syncGlob'), '**/node_modules/**');
    let sent = 0;
    for (const uri of files) {
        if (api !== state.client) return;
        try { if (await push(uri)) ++sent; } catch (error) { print('Sync failed for ' + relative_path(uri) + ': ' + error.message); }
    }
    print('Synced ' + sent + ' file' + (sent === 1 ? '' : 's') + ' to the device workspace');
    if (!quiet) vscode.window.showInformationMessage('LuaBNM synced ' + sent + ' file(s).');
}

async function run(document) {
    const api = require_client();
    if (!api) return;
    const target = document || (vscode.window.activeTextEditor && vscode.window.activeTextEditor.document);
    if (!target || !is_script(target)) return vscode.window.showWarningMessage('Open a .luab or .lua file first.');
    if (state.saving.has(target)) return;
    if (target.isDirty) {
        state.saving.add(target);
        try {
            if (!await target.save()) return;
        } finally {
            state.saving.delete(target);
        }
    }
    if (api !== state.client) return;
    state.channel.show(true);
    print('> run ' + relative_path(target.uri));
    try {
        if (config().get('syncOnSave') && !await push(target.uri)) return;
        const result = await api.post('/api/bridge/run', {
            code: target.getText(), name: relative_path(target.uri), main: config().get('runOnMainThread')
        });
        print(result.output);
    } catch (error) {
        print('Run failed: ' + error.message);
    }
}

async function stop() {
    const api = require_client();
    if (!api) return;
    try {
        await api.post('/api/lua/stop', {});
        print('> stopped');
    } catch (error) {
        print('Stop failed: ' + error.message);
    }
}

async function on_save(document) {
    if (!state.client || state.saving.has(document) || !is_script(document)) return;
    try {
        if (config().get('runOnSave')) await run(document);
        else if (config().get('syncOnSave')) await push(document.uri);
    } catch (error) {
        print('Sync failed for ' + relative_path(document.uri) + ': ' + error.message);
    }
}

async function on_delete(event) {
    const api = state.client;
    if (!api) return;
    for (const uri of event.files) {
        if (api !== state.client) return;
        const path = relative_path(uri);
        if (!state.mirrored.has(path)) continue;
        try {
            const result = await api.post('/api/bridge/remove', { path });
            if (api !== state.client) return;
            if (!result.ok) throw Error('Device did not remove the file');
            state.mirrored.delete(path);
        } catch (error) {
            print('Remove failed for ' + path + ': ' + error.message);
        }
    }
}

function activate(context) {
    state.channel = vscode.window.createOutputChannel('LuaBNM');
    state.status = vscode.window.createStatusBarItem(vscode.StatusBarAlignment.Left, 50);
    state.status.command = 'luabnm.connect';
    set_status('offline', 'Click to connect', false);
    state.status.show();
    register_completions(context, () => state.client, print);
    context.subscriptions.push(
        state.channel, state.status,
        vscode.commands.registerCommand('luabnm.connect', connect),
        vscode.commands.registerCommand('luabnm.disconnect', disconnect),
        vscode.commands.registerCommand('luabnm.run', () => run()),
        vscode.commands.registerCommand('luabnm.stop', stop),
        vscode.commands.registerCommand('luabnm.sync', () => sync_workspace(false)),
        vscode.commands.registerCommand('luabnm.showOutput', () => state.channel.show(true)),
        vscode.workspace.onDidSaveTextDocument(on_save),
        vscode.workspace.onDidDeleteFiles(on_delete)
    );
}

function deactivate() {
    clearTimeout(state.poll);
}

module.exports = { activate, deactivate };
