import assert from 'node:assert/strict';
import {deflateRawSync} from 'node:zlib';
import {read_apk,read_local} from '../third_party/rewind/src/Rewind.Web/wwwroot/apk.js';
const crc=(bytes)=>{let n=0xffffffff;for(const byte of bytes){n^=byte;for(let i=0;i<8;i++)n=n&1?0xedb88320^(n>>>1):n>>>1;}return (n^0xffffffff)>>>0;};
function zip(entries){
  const local=[],central=[];let offset=0;
  for(const entry of entries){
    const name=Buffer.from(entry.name),data=Buffer.from(entry.data),method=entry.method??8,packed=method===8?deflateRawSync(data):data;
    const local_header=Buffer.alloc(30),central_header=Buffer.alloc(46),checksum=(crc(data)+(entry.bad_crc?1:0))>>>0;
    local_header.writeUInt32LE(0x04034b50,0);local_header.writeUInt16LE(20,4);local_header.writeUInt16LE(method,8);local_header.writeUInt32LE(checksum,14);local_header.writeUInt32LE(packed.length,18);local_header.writeUInt32LE(data.length,22);local_header.writeUInt16LE(name.length,26);
    central_header.writeUInt32LE(0x02014b50,0);central_header.writeUInt16LE(20,4);central_header.writeUInt16LE(20,6);central_header.writeUInt16LE(method,10);central_header.writeUInt32LE(checksum,16);central_header.writeUInt32LE(packed.length,20);central_header.writeUInt32LE(data.length,24);central_header.writeUInt16LE(name.length,28);central_header.writeUInt32LE(offset,42);
    local.push(local_header,name,packed);central.push(central_header,name);offset+=local_header.length+name.length+packed.length;
  }
  const directory=Buffer.concat(central),end=Buffer.alloc(22);end.writeUInt32LE(0x06054b50,0);end.writeUInt16LE(entries.length,8);end.writeUInt16LE(entries.length,10);end.writeUInt32LE(directory.length,12);end.writeUInt32LE(offset,16);
  return new Blob([...local,directory,end]);
}
const binary=Buffer.alloc(128,0x12),metadata=Buffer.alloc(96,0x34),version=Buffer.from('UnityFS\0'+'2021.3.21f1\0');
const entries=[{name:'lib/arm64-v8a/libil2cpp.so',data:binary,method:0},{name:'assets/bin/Data/Managed/Metadata/global-metadata.dat',data:metadata},{name:'assets/bin/Data/globalgamemanagers',data:version}];
let counts=[];
const result=await read_apk(zip(entries),(_,done,total)=>counts.push([done,total]));
assert.deepEqual(Buffer.from(result.binary),binary);assert.deepEqual(Buffer.from(result.metadata),metadata);assert.deepEqual(Buffer.from(result.versionHead),version);assert.deepEqual(counts,[[0,3],[1,3],[2,3],[3,3]]);
await assert.rejects(read_apk(zip(entries.slice(1))),/No standard ARM64/);
await assert.rejects(read_apk(zip([...entries,entries[0]])),/duplicate/);
await assert.rejects(read_apk(zip([...entries,{name:'../outside',data:'x'}])),/Unsafe/);
await assert.rejects(read_apk(zip([entries[0],{...entries[1],bad_crc:true},entries[2]])),/integrity/);
await assert.rejects(read_apk(zip(entries).slice(0,40)),/directory/);
assert.equal((await read_local(new Blob([binary]),1024)).length,128);await assert.rejects(read_local(new Blob([binary]),64),/limit/);
console.log('APK extraction, version carrier, integrity and exact progress tests passed');
const {read_registered}=await import('../third_party/rewind/src/Rewind.Web/wwwroot/apk.js');
const generation='0123456789abcdef0123456789abcdef';
const requests=[],transfers=[];
const registered=await read_registered(generation,(message,done,total)=>transfers.push([message,done,total]),async(path,options)=>{
  requests.push(path);
  assert.equal(options.headers['X-BNM-Rewind-Input'],generation);
  const buffer=path.endsWith('/binary')?binary:metadata;
  return new Response(buffer,{headers:{'Content-Length':String(buffer.length)}});
});
assert.deepEqual(requests,['/rewind/input/binary','/rewind/input/metadata']);
assert.deepEqual(Buffer.from(registered.binary),binary);
assert.deepEqual(Buffer.from(registered.metadata),metadata);
assert(transfers.some(([,done,total])=>done===total));
await assert.rejects(read_registered('bad',undefined,async()=>assert.fail()),/changed/);
await assert.rejects(read_registered(generation,undefined,async()=>new Response('',{status:409})),/unavailable/);
await assert.rejects(read_registered(generation,undefined,async()=>new Response('bad',{headers:{'Content-Length':'2'}})),/exceeds/);
await assert.rejects(read_registered(generation,undefined,async()=>new Response('a',{headers:{'Content-Length':'2'}})),/incomplete/);
console.log('Registered input byte transfer, generation guard, size and failure checks passed');
