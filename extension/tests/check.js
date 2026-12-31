/*
 * check.js
 * Verify completion contexts, the .vsix layout and the manifest.
 */

const assert = require('assert');
const fs = require('fs');
const path = require('path');
const Module = require('module');
const { execFileSync } = require('child_process');

const original = Module._load;
Module._load = function (request, ...rest) {
    if (request === 'vscode') return { CompletionItemKind: {}, ThemeColor: class {}, languages: {}, window: {}, workspace: {} };
    return original.call(this, request, ...rest);
};
const { find_context } = require('../src/completion');

const cases = [
    ['local c = find_class("Unity', { kind: 'class', typed: 'Unity' }],
    ["find_class('UnityEngine.Cam", { kind: 'class', typed: 'UnityEngine.Cam' }],
    ['find_class("UnityEngine.Camera", "Assem', { kind: 'assembly', typed: 'Assem' }],
    ['has_class("Play', { kind: 'class', typed: 'Play' }],
    ['find_objects_of_type("UnityEngine.Rigid', { kind: 'class', typed: 'UnityEngine.Rigid' }],
    ['dump_class("Gor', { kind: 'class', typed: 'Gor' }],
    ['mod:patch("Tra', { kind: 'class', typed: 'Tra' }],
    ['speed_mod:patch ("Training", "Sp', { kind: 'method', class: 'Training', typed: 'Sp' }],
    ['hook_signature("Training", "Mo', { kind: 'method', class: 'Training', typed: 'Mo' }],
    ['hook_method("Gor', { kind: 'class', typed: 'Gor' }],
    ['hook_method("GorillaLocomotion.Player", "Anti', { kind: 'method', class: 'GorillaLocomotion.Player', typed: 'Anti' }],
    ['assembly("Assembly-C', { kind: 'assembly', typed: 'Assembly-C' }],
    ['find_class("A"):get_method("get_', { kind: 'method', class: 'A', typed: 'get_' }],
    ['local x = 5', null]
];
for (const [text, expected] of cases) {
    const got = find_context(text);
    if (expected === null) assert.strictEqual(got, null, text);
    else assert.deepStrictEqual({ ...got }, expected, text);
}

const root = path.resolve(__dirname, '..');
const output = fs.mkdtempSync(path.join(require('os').tmpdir(), 'luabnm-'));
execFileSync(process.execPath, [path.join(root, 'tools/build_vsix.js'), output], { stdio: 'pipe' });
const vsix = fs.readdirSync(output).find(name => name.endsWith('.vsix'));
assert(vsix, 'vsix was not written');
const bytes = fs.readFileSync(path.join(output, vsix));
assert.strictEqual(bytes.readUInt32LE(0), 0x04034b50, 'zip signature');
const end = bytes.lastIndexOf(Buffer.from([0x50, 0x4b, 0x05, 0x06]));
const count = bytes.readUInt16LE(end + 10);
const directory = bytes.readUInt32LE(end + 16);
const names = [];
let at = bytes.readUInt32LE(end + 16);
for (let i = 0; i < count; ++i) {
    assert.strictEqual(bytes.readUInt32LE(at), 0x02014b50, 'central entry ' + i);
    const length = bytes.readUInt16LE(at + 28);
    names.push(bytes.slice(at + 46, at + 46 + length).toString());
    at += 46 + length;
}
for (const needed of ['[Content_Types].xml', 'extension.vsixmanifest', 'extension/package.json', 'extension/src/extension.js', 'extension/src/completion.js', 'extension/src/infer.js', 'extension/src/client.js', 'extension/syntaxes/luabnm.tmLanguage.json'])
    assert(names.includes(needed), 'missing ' + needed);
assert(directory > 0);

const manifest = JSON.parse(fs.readFileSync(path.join(root, 'package.json'), 'utf8'));
assert(manifest.contributes.languages[0].extensions.includes('.luab'), '.luab registered');
for (const command of manifest.contributes.commands) assert(fs.readFileSync(path.join(root, 'src/extension.js'), 'utf8').includes("'" + command.command + "'"), command.command);
fs.rmSync(output, { recursive: true, force: true });
console.log('extension checks passed: ' + cases.length + ' completion contexts, ' + names.length + ' package entries');
