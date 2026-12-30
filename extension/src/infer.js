/*
 * infer.js
 * Work out the managed type of a Lua expression so member completion can list real fields, properties and methods.
 */

/*infer:begin*/
const infer_vector_members = {
    'UnityEngine.Vector2': [['x', 'field', 'number'], ['y', 'field', 'number'], ['length', 'method', 'number'], ['normalized', 'method', 'UnityEngine.Vector2'], ['dot', 'method', 'number'], ['distance', 'method', 'number']],
    'UnityEngine.Vector3': [['x', 'field', 'number'], ['y', 'field', 'number'], ['z', 'field', 'number'], ['length', 'method', 'number'], ['normalized', 'method', 'UnityEngine.Vector3'], ['dot', 'method', 'number'], ['distance', 'method', 'number']],
    'UnityEngine.Vector4': [['x', 'field', 'number'], ['y', 'field', 'number'], ['z', 'field', 'number'], ['w', 'field', 'number'], ['length', 'method', 'number'], ['normalized', 'method', 'UnityEngine.Vector4'], ['dot', 'method', 'number'], ['distance', 'method', 'number']],
    'UnityEngine.Quaternion': [['x', 'field', 'number'], ['y', 'field', 'number'], ['z', 'field', 'number'], ['w', 'field', 'number']],
    'UnityEngine.Color': [['r', 'field', 'number'], ['g', 'field', 'number'], ['b', 'field', 'number'], ['a', 'field', 'number']]
};

const infer_component_calls = new Set(['get_component', 'add_component', 'get_component_in_children', 'GetComponent', 'AddComponent', 'GetComponentInChildren', 'GetComponentInParent']);
const infer_sugar = ['get_component', 'add_component', 'get_component_in_children', 'get_field', 'set_field', 'get_method', 'get_generic_method', 'get_class', 'is_valid', 'list_methods', 'list_fields', 'list_properties', 'list_members', 'dump', 'debug_info'];

function infer_string_arg(text) {
    const m = /^\s*(?:"([^"]*)"|'([^']*)')/.exec(text);
    return m ? (m[1] !== undefined ? m[1] : m[2]) : null;
}

function infer_split_chain(text) {
    const head = /^\s*([A-Za-z_][A-Za-z0-9_]*)/.exec(text);
    if (!head) return null;
    const parts = [];
    let at = head[0].length;
    while (at < text.length) {
        const rest = text.slice(at);
        let m;
        if ((m = /^\s*\(((?:[^()"']|"[^"]*"|'[^']*')*)\)/.exec(rest))) parts.push({ call: m[1] });
        else if ((m = /^\s*\[((?:[^\]"']|"[^"]*"|'[^']*')*)\]/.exec(rest))) parts.push({ index: m[1] });
        else if ((m = /^\s*\.\s*([A-Za-z_][A-Za-z0-9_]*)/.exec(rest))) parts.push({ dot: m[1] });
        else if ((m = /^\s*:\s*([A-Za-z_][A-Za-z0-9_]*)/.exec(rest))) parts.push({ colon: m[1] });
        else break;
        at += m[0].length;
    }
    return at >= text.trim().length ? { head: head[1], parts } : null;
}

function infer_element(type) {
    return type && type.array ? { name: type.name } : null;
}

async function infer_member_type(type, name, call_args, members_of) {
    if (infer_vector_members[type.name]) {
        const hit = infer_vector_members[type.name].find(row => row[0] === name);
        return hit && hit[2].includes('.') ? { name: hit[2] } : null;
    }
    if (infer_component_calls.has(name)) {
        const wanted = infer_string_arg(call_args || '');
        return wanted ? { name: wanted } : null;
    }
    if (name === 'get_class') return { ...type, class_ref: true };
    const rows = await members_of(type.name, type.assembly);
    const hit = rows.find(row => row.name === name && (row.kind !== 'method' || call_args !== undefined)) || rows.find(row => row.name === name);
    if (!hit || !hit.type || hit.type === '?') return null;
    const array = /\[\]$/.test(hit.type);
    return { name: array ? hit.type.slice(0, -2) : hit.type, array };
}

async function infer_chain(text, source, members_of, depth) {
    if (depth > 8) return null;
    const chain = infer_split_chain(text);
    if (!chain) return null;
    let type = null;
    let parts = chain.parts;
    const head = chain.head;
    if (head === 'find_class' && parts[0] && parts[0].call !== undefined) {
        const name = infer_string_arg(parts[0].call);
        if (!name) return null;
        const second = /^\s*(?:"[^"]*"|'[^']*')\s*,\s*["']([^"']+)["']/.exec(parts[0].call);
        type = { name, class_ref: true };
        if (second) type.assembly = second[1];
        parts = parts.slice(1);
    } else if (((head === 'asset_bundle' && parts[0]?.dot === 'load_from_file') || (head === 'AssetBundle' && parts[0]?.dot === 'LoadFromFile')) && parts[1]?.call !== undefined) {
        type = { name: 'UnityEngine.AssetBundle' };
        parts = parts.slice(2);
    } else if (head === 'find_object' && parts[0] && parts[0].call !== undefined) {
        type = { name: 'UnityEngine.GameObject' };
        parts = parts.slice(1);
    } else if (head === 'find_objects_of_type' && parts[0] && parts[0].call !== undefined) {
        const name = infer_string_arg(parts[0].call);
        if (!name) return null;
        type = { name, array: true };
        parts = parts.slice(1);
    } else if (/^(vec2|vec3|vec4|quat|color)$/.test(head) && parts[0] && parts[0].call !== undefined) {
        type = { name: { vec2: 'UnityEngine.Vector2', vec3: 'UnityEngine.Vector3', vec4: 'UnityEngine.Vector4', quat: 'UnityEngine.Quaternion', color: 'UnityEngine.Color' }[head] };
        parts = parts.slice(1);
    } else if (head === 'scene') {
        const first = parts[0];
        if (first && first.dot === 'find_objects_of_type' && parts[1] && parts[1].call !== undefined) {
            const name = infer_string_arg(parts[1].call);
            if (!name) return null;
            type = { name, array: true };
            parts = parts.slice(2);
        } else if (first && first.dot === 'get_objects') {
            type = { name: 'UnityEngine.GameObject', array: true };
            parts = parts.slice(first && parts[1] && parts[1].call !== undefined ? 2 : 1);
        } else if (first && (first.dot === 'find_object' || first.index !== undefined || first.dot)) {
            type = { name: 'UnityEngine.GameObject' };
            parts = parts.slice(first.dot === 'find_object' && parts[1] && parts[1].call !== undefined ? 2 : 1);
        } else return null;
    } else {
        type = await infer_variable(head, source, members_of, depth + 1);
        if (!type) return null;
    }
    for (let i = 0; i < parts.length && type; ++i) {
        const part = parts[i];
        if (part.index !== undefined) {
            type = infer_element(type);
        } else if (part.call !== undefined) {
            continue;
        } else {
            const name = part.dot || part.colon;
            const next = parts[i + 1];
            const args = next && next.call !== undefined ? next.call : (part.colon ? '' : undefined);
            if (type.array) return null;
            type = await infer_member_type(type, name, args, members_of);
        }
    }
    return type;
}

async function infer_variable(name, source, members_of, depth) {
    const self_hook = new RegExp('hook_method\\(\\s*["\']([^"\']+)["\']\\s*,[^\\n]*?function\\s*\\(\\s*' + name + '\\b').exec(source);
    if (self_hook) return { name: self_hook[1] };
    const loop = new RegExp('for\\s+[A-Za-z_][\\w]*\\s*,\\s*' + name + '\\s+in\\s+ipairs\\s*\\((.*)\\)\\s*do').exec(source);
    if (loop) {
        const list = await infer_chain(loop[1], source, members_of, depth + 1);
        if (list && list.array) return { name: list.name };
    }
    const pattern = new RegExp('(?:^|\\n)[ \\t]*(?:local\\s+)?' + name + '\\s*=\\s*([^\\n]+)', 'g');
    let last = null;
    let m;
    while ((m = pattern.exec(source))) last = m[1].replace(/\s*--.*$/, '').replace(/;\s*$/, '');
    return last ? infer_chain(last, source, members_of, depth + 1) : null;
}

async function infer_members(source_before, members_of) {
    const line = source_before.slice(source_before.lastIndexOf('\n') + 1);
    const m = /((?:[A-Za-z_][A-Za-z0-9_]*)(?:\s*(?:\((?:[^()"']|"[^"]*"|'[^']*')*\)|\[(?:[^\]"']|"[^"]*"|'[^']*')*\]|\.\s*[A-Za-z_][A-Za-z0-9_]*|:\s*[A-Za-z_][A-Za-z0-9_]*))*)\s*([.:])\s*([A-Za-z0-9_]*)$/.exec(line);
    if (!m) return null;
    const type = await infer_chain(m[1], source_before.slice(0, source_before.length - line.length), members_of, 0);
    if (!type || type.array) return null;
    let rows;
    if (infer_vector_members[type.name]) rows = infer_vector_members[type.name].map(row => ({ name: row[0], kind: row[1], type: row[2], static: false, params: '' }));
    else rows = await members_of(type.name, type.assembly);
    const typed = m[3].toLowerCase();
    const wanted = rows.filter(row => row.name.toLowerCase().startsWith(typed) || (typed.length > 1 && row.name.toLowerCase().includes(typed)));
    const colon = m[2] === ':';
    let pick = wanted.filter(row => colon ? row.kind === 'method' : row.kind !== 'method' || type.class_ref);
    if (!pick.length) pick = wanted;
    const items = pick.map(row => ({ name: row.name, kind: row.kind, type: row.type, params: row.params, static: row.static }));
    if (colon && !infer_vector_members[type.name]) for (const name of infer_sugar) if (name.startsWith(typed)) items.push({ name, kind: 'sugar', type: '', params: '', static: false });
    return { start: m[3].length, type: type.name, items };
}
/*infer:end*/

if (typeof module !== 'undefined') module.exports = { infer_members, infer_chain, infer_split_chain, infer_vector_members };
