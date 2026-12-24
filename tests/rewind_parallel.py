import subprocess
import tempfile
import zipfile
from pathlib import Path

root = Path(__file__).resolve().parents[1]
module = root / 'third_party/rewind/src/Rewind.Web/wwwroot/parallel.js'
with tempfile.TemporaryDirectory() as work:
    expected = {}
    for i in range(4):
        with zipfile.ZipFile(Path(work) / f'{i}.zip', 'w', compression=zipfile.ZIP_DEFLATED) as archive:
            for j in range(256):
                name = f'src/Сборка{i}/Type{j}.cs'
                expected[name] = f'class T{i}_{j} {{}}'.encode()
                archive.writestr(name, expected[name])
    with zipfile.ZipFile(Path(work) / 'wide.zip', 'w') as archive:
        for i in range(65536):
            archive.writestr(f'src/Test/T{i}.cs', b'x')
    subprocess.run(['node', '--input-type=module', '-e', '''
import {readFileSync,writeFileSync} from 'node:fs';
import {pathToFileURL} from 'node:url';
import assert from 'node:assert/strict';
const {join_archives,worker_count,combine_summary,source_plan,aggregate_progress}=await import(pathToFileURL(process.argv[1]));
globalThis.Worker=class {};
const pc={hardwareConcurrency:16,userAgent:'Desktop'};
assert.equal(worker_count({assembly:'*'},pc),15);
assert.equal(worker_count({assembly:'*',workers:8},pc),8);
assert.equal(worker_count({assembly:'*',workers:1},pc),1);
assert.equal(worker_count({assembly:'Game'},pc),15);
assert.equal(worker_count({assembly:'Game',workers:128},pc),128);
assert.equal(worker_count({assembly:'Game',workers:256},pc),128);
assert.equal(worker_count({assembly:'*',typeFilter:'Game'},pc),15);
const plan=source_plan({'Game.dll':'Game','Small.dll':'Small'},{'Game.dll':1000,'Small.dll':10},8);
assert.equal(plan.flat().filter(x=>x.file==='Game.dll').length,8);
assert.equal(source_plan({'Game.dll':'Game'},{'Game.dll':1000},128,{'Game.dll':3}).flat().length,3);
assert.deepEqual(plan.flat().filter(x=>x.file==='Game.dll').map(x=>x.index).sort((a,b)=>a-b),[0,1,2,3,4,5,6,7]);
assert.equal(aggregate_progress([{recover_methods:{done:2,total:5}},{recover_methods:{done:3,total:10}}],2,['recover_methods']).done,5);
assert.equal(aggregate_progress([{recover_methods:{done:2,total:5}}],2,['recover_methods']).done,undefined);
const inputs=[0,1,2,3].map(i=>readFileSync(i+'.zip'));
assert.throws(()=>join_archives([inputs[0],inputs[0]]),/Duplicate/);
assert.throws(()=>join_archives([inputs[1].slice(0,30)]),/Invalid/);
assert.throws(()=>combine_summary([{summary:{key:'a',source_types:2}},{summary:{key:'b',source_types:2}}],5),/Incomplete/);
assert.throws(()=>combine_summary([{summary:{key:'a',source_types:2,source_expected:3}}],5),/Incomplete C# source/);
let combined=join_archives(inputs);
assert.deepEqual(join_archives(inputs),combined);
const parts=[{summary:{key:'a',source_types:0,assemblies_written:5,ordinary_methods:10}},{summary:{key:'a',source_types:0,assemblies_written:1,ordinary_methods:12}}];
const source=[{summary:{source_types:20,source_types_with_errors:1}},{summary:{source_types:10,source_types_with_errors:2}}];
const summary=JSON.parse(combine_summary(parts,5,source,true));
assert.equal(summary.assemblies_written,5);assert.equal(summary.ordinary_methods,22);assert.equal(summary.source_types,30);assert.equal(summary.source_types_with_errors,3);
assert.throws(()=>combine_summary([{summary:{...parts[0].summary,method_set:'one'}},{summary:{...parts[1].summary,method_set:'two'}}],5,source,true),/Different method sets/);
const wide=join_archives([readFileSync('wide.zip'),inputs[0]],true);
writeFileSync('wide_result.zip',new Uint8Array(await wide.arrayBuffer()));
const ui=readFileSync(process.argv[2],'utf8');
const read_zip=new Function(ui.slice(ui.indexOf('function rewind_zip_path('),ui.indexOf('async function rewind_import_zip('))+';return rewind_zip_files;')();
const files=await read_zip(wide);
assert.equal(files.length,65536+256);
assert.equal(await files[65535].text(),'x');
writeFileSync('archive.zip',combined);
''', str(module),str(root / 'BNMExplorerDEBUG/app/src/main/cpp/explorer/explorer_html.cpp')], cwd=work, check=True)
    with zipfile.ZipFile(Path(work) / 'wide_result.zip') as archive:
        assert len(archive.namelist()) == 65536 + 256
        assert archive.read('src/Test/T65535.cs') == b'x'
        assert archive.testzip() is None
    with zipfile.ZipFile(Path(work) / 'archive.zip') as archive:
        assert len(archive.namelist()) == len(expected)
        assert all(archive.read(k) == v for k,v in expected.items())
print('Parallel ZIP, worker selection and mismatched input checks passed')
