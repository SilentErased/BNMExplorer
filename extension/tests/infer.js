/*
 * infer.js
 * Check type inference for member completion against a fake game.
 */

const assert = require('assert');
const { infer_members } = require('../src/infer');

const row = (name, kind, type, params = '', is_static = false) => ({ name, kind, type, params, static: is_static });
const classes = {
    'GorillaLocomotion.Player': [row('headCollider', 'field', 'UnityEngine.SphereCollider'), row('bodyCollider', 'field', 'UnityEngine.CapsuleCollider'), row('GetComponent', 'method', 'UnityEngine.Component', 'string type'), row('AntiTeleportTechnology', 'method', 'System.Void'), row('transform', 'property', 'UnityEngine.Transform')],
    'UnityEngine.Component': [row('transform', 'property', 'UnityEngine.Transform'), row('gameObject', 'property', 'UnityEngine.GameObject')],
    'UnityEngine.GameObject': [row('transform', 'property', 'UnityEngine.Transform'), row('SetActive', 'method', 'System.Void', 'bool value')],
    'UnityEngine.Transform': [row('position', 'property', 'UnityEngine.Vector3'), row('forward', 'property', 'UnityEngine.Vector3'), row('rotation', 'property', 'UnityEngine.Quaternion'), row('parent', 'property', 'UnityEngine.Transform'), row('Translate', 'method', 'System.Void', 'Vector3 translation'), row('GetChild', 'method', 'UnityEngine.Transform', 'int index')],
    'UnityEngine.SphereCollider': [row('transform', 'property', 'UnityEngine.Transform'), row('radius', 'property', 'System.Single')],
    'UnityEngine.Camera': [row('main', 'property', 'UnityEngine.Camera', '', true), row('fieldOfView', 'property', 'System.Single'), row('transform', 'property', 'UnityEngine.Transform')]
};
const members_of = async name => classes[name] || [];

async function names(text) {
    const result = await infer_members(text, members_of);
    return result ? { type: result.type, names: result.items.map(i => i.name) } : null;
}

(async () => {
    let r = await names('local transform = find_class("GorillaLocomotion.Player").transform\ntransform.');
    assert.strictEqual(r.type, 'UnityEngine.Transform');
    assert(['position', 'forward', 'rotation', 'parent'].every(n => r.names.includes(n)), 'transform members: ' + r.names);

    r = await names('local player = find_object("Player")\nlocal t = player.transform\nt.pos');
    assert.deepStrictEqual(r.names, ['position']);

    r = await names('hook_method("GorillaLocomotion.Player", "AntiTeleportTechnology", 0, function(self)\n  local tr = self.headCollider.transform\n  tr.');
    assert(r.names.includes('position'), 'hook self chain');

    r = await names('hook_method("GorillaLocomotion.Player", "AntiTeleportTechnology", 0, function(self)\n  self.');
    assert.strictEqual(r.type, 'GorillaLocomotion.Player');
    assert(r.names.includes('headCollider') && r.names.includes('transform'));

    r = await names('local cam = find_class("UnityEngine.Camera")\ncam.main.transform.position.');
    assert.strictEqual(r.type, 'UnityEngine.Vector3');
    assert.deepStrictEqual(r.names, ['x', 'y', 'z']);

    r = await names('local pos = vec3(1,2,3)\npos:');
    assert(r.names.includes('normalized') && r.names.includes('dot'));

    r = await names('local go = scene["Main Camera"]\nlocal cam = go:get_component("UnityEngine.Camera")\ncam.');
    assert.strictEqual(r.type, 'UnityEngine.Camera');
    assert(r.names.includes('fieldOfView'));

    r = await names('for _, cam in ipairs(find_objects_of_type("UnityEngine.Camera")) do\n  cam.tra');
    assert.deepStrictEqual(r.names, ['transform']);

    r = await names('local cams = find_objects_of_type("UnityEngine.Camera")\ncams[1].transform.GetChild');
    assert.deepStrictEqual(r.names, ['GetChild']);
    r = await names('local cams = find_objects_of_type("UnityEngine.Camera")\ncams[1].transform:Get');
    assert.deepStrictEqual(r.names.filter(n => n === 'GetChild'), ['GetChild']);

    r = await names('local t = find_class("UnityEngine.Camera").main.transform\nlocal child = t:GetChild(0)\nchild.');
    assert(r.names.includes('position'), 'method return type');

    assert.strictEqual(await names('local x = unknown_thing\nx.'), null);
    assert.strictEqual(await names('print('), null);
    assert.strictEqual(await names('local a = b\nlocal b = a\na.'), null);
    console.log('inference checks passed');
})().catch(error => { console.error(error); process.exit(1); });
