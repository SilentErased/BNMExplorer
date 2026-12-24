const max_binary=256*1024*1024,max_metadata=64*1024*1024,max_apk=1024*1024*1024;
const decoder=new TextDecoder('utf-8',{fatal:true});
const crc_table=Uint32Array.from({length:256},(_,i)=>{let n=i;for(let j=0;j<8;j++)n=n&1?0xedb88320^(n>>>1):n>>>1;return n>>>0;});
function crc_update(crc,bytes){for(let i=0;i<bytes.length;i++)crc=crc_table[(crc^bytes[i])&255]^(crc>>>8);return crc>>>0;}
function as_blob(value){if(value instanceof Blob)return value;if(value instanceof ArrayBuffer)return new Blob([value]);if(ArrayBuffer.isView(value))return new Blob([value]);throw new Error('Expected a local file');}
async function view(file,offset,size){if(!Number.isSafeInteger(offset)||!Number.isSafeInteger(size)||offset<0||size<0||offset+size>file.size)throw new Error('APK entry outside input');return new DataView(await file.slice(offset,offset+size).arrayBuffer());}
function valid_path(name){return name.length>0&&name.length<4096&&!name.startsWith('/')&&!name.includes('\\')&&!name.includes('\0')&&!name.split('/').some(part=>part==='.'||part==='..');}
async function directory(file){
  const start=Math.max(0,file.size-65557),tail=await view(file,start,file.size-start);
  let end=-1;
  for(let i=tail.byteLength-22;i>=0;i--)if(tail.getUint32(i,true)===0x06054b50&&i+22+tail.getUint16(i+20,true)===tail.byteLength){end=i;break;}
  if(end<0)throw new Error('APK ZIP directory not found');
  const count=tail.getUint16(end+10,true),length=tail.getUint32(end+12,true),offset=tail.getUint32(end+16,true);
  if(tail.getUint16(end+4,true)||tail.getUint16(end+6,true)||tail.getUint16(end+8,true)!==count||count===65535||length>32*1024*1024||offset+length>start+end)throw new Error('Unsupported or malformed APK ZIP directory');
  const data=await view(file,offset,length),entries=new Map();let pos=0;
  for(let i=0;i<count;i++){
    if(pos+46>length||data.getUint32(pos,true)!==0x02014b50)throw new Error('Invalid APK ZIP directory');
    const flags=data.getUint16(pos+8,true),method=data.getUint16(pos+10,true),crc=data.getUint32(pos+16,true),packed=data.getUint32(pos+20,true),size=data.getUint32(pos+24,true);
    const name_length=data.getUint16(pos+28,true),extra_length=data.getUint16(pos+30,true),comment_length=data.getUint16(pos+32,true),local=data.getUint32(pos+42,true),next=pos+46+name_length+extra_length+comment_length;
    if(next>length||local+30>offset||data.getUint16(pos+34,true)!==0)throw new Error('Invalid APK entry');
    const name=decoder.decode(new Uint8Array(data.buffer,pos+46,name_length));pos=next;
    if(!valid_path(name)||entries.has(name))throw new Error('Unsafe or duplicate APK entry');
    entries.set(name,{name,flags,method,crc,packed,size,local,directory:offset});
  }
  if(pos!==length)throw new Error('APK ZIP directory length mismatch');
  return entries;
}
async function content(file,entry){
  if(entry.flags&1||![0,8].includes(entry.method)||entry.size===0xffffffff||entry.packed===0xffffffff)throw new Error('Unsupported compressed or encrypted APK entry');
  const local=await view(file,entry.local,30);
  if(local.getUint32(0,true)!==0x04034b50||local.getUint16(8,true)!==entry.method||local.getUint16(6,true)!==entry.flags)throw new Error('Mismatched APK local header');
  const name_length=local.getUint16(26,true),extra_length=local.getUint16(28,true),offset=entry.local+30+name_length+extra_length;
  if(offset+entry.packed>entry.directory||decoder.decode(new Uint8Array((await view(file,entry.local+30,name_length)).buffer))!==entry.name)throw new Error('APK entry range or name mismatch');
  if(entry.method===0&&entry.packed!==entry.size)throw new Error('Invalid stored APK entry');
  let stream=file.slice(offset,offset+entry.packed).stream();
  if(entry.method===8)stream=stream.pipeThrough(new DecompressionStream('deflate-raw'));
  return stream;
}
async function extract(file,entry,limit,prefix=false){
  if(!prefix&&entry.size>limit)throw new Error('APK file exceeds recovery limit: '+entry.name);
  const expected=Math.min(entry.size,limit),out=new Uint8Array(expected),reader=(await content(file,entry)).getReader();let offset=0,crc=0xffffffff;
  try{
    while(true){
      const {value,done}=await reader.read();if(done)break;
      if(prefix){const take=Math.min(value.length,out.length-offset);out.set(value.subarray(0,take),offset);offset+=take;if(offset===out.length){await reader.cancel();break;}}
      else{if(value.length>out.length-offset)throw new Error('APK decompressed length exceeds declaration');out.set(value,offset);offset+=value.length;crc=crc_update(crc,value);}
    }
  }finally{reader.releaseLock();}
  if(offset!==expected||(!prefix&&((crc^0xffffffff)>>>0)!==entry.crc))throw new Error('APK entry integrity check failed');
  return out;
}
export async function read_apk_metadata(value){
  const apk=as_blob(value);
  if(apk.size<22||apk.size>max_apk)throw Error('Invalid APK size');
  const entry=(await directory(apk)).get('assets/bin/Data/Managed/Metadata/global-metadata.dat');
  if(!entry)throw Error('No standard IL2CPP metadata found in APK');
  return extract(apk,entry,max_metadata);
}
export async function read_apk(value,progress=()=>{}){
  const apk=as_blob(value);if(apk.size<22||apk.size>max_apk)throw new Error('APK exceeds 1 GiB or is invalid');
  const entries=await directory(apk),binary=entries.get('lib/arm64-v8a/libil2cpp.so');
  if(!binary)throw new Error('No standard ARM64 libil2cpp.so found in APK');
  const metadata=entries.get('assets/bin/Data/Managed/Metadata/global-metadata.dat');
  if(!metadata)throw new Error('No standard IL2CPP metadata found in APK');
  progress('Reading ARM64 binary and metadata',0,3);
  const [binary_bytes,metadata_bytes]=await Promise.all([extract(apk,binary,max_binary),extract(apk,metadata,max_metadata)]);
  progress('Metadata ready',1,3);
  progress('Detecting Unity version',2,3);
  let version_head=new Uint8Array(0);
  for(const name of ['globalgamemanagers','data.unity3d','mainData','level0','unity default resources','unity_builtin_extra','globalgamemanagers.assets']){
    const entry=entries.get('assets/bin/Data/'+name);if(!entry)continue;
    const candidate=await extract(apk,entry,4096,true);
    if(/(?:20\d\d|600\d)\.\d+\.\d+[fabp]\d+/.test(new TextDecoder('latin1').decode(candidate))){version_head=candidate;break;}
  }
  progress('APK files ready',3,3);return {binary:binary_bytes,metadata:metadata_bytes,versionHead:version_head};
}
export async function read_local(value,limit){const blob=as_blob(value);if(blob.size<64||blob.size>limit)throw new Error('Local file exceeds recovery limit or is too small');return new Uint8Array(await blob.arrayBuffer());}

export async function read_registered(generation, progress=()=>{}, fetcher=fetch){
  if(typeof generation!=='string'||!/^[a-f0-9]{32}$/.test(generation))throw new Error('Registered input changed');
  const read=async(name,limit)=>{
    const response=await fetcher('/rewind/input/'+name,{cache:'no-store',credentials:'same-origin',redirect:'error',headers:{'X-BNM-Rewind-Input':generation}});
    if(!response.ok)throw new Error('Developer input is unavailable ('+response.status+'). Reopen Full Game Analysis or use local files.');
    const total=Number(response.headers.get('Content-Length'));
    if(!Number.isSafeInteger(total)||total<=0||total>limit||!response.body)throw new Error('Invalid registered '+name+' size');
    const reader=response.body.getReader(),bytes=new Uint8Array(total);
    let offset=0;
    try{
      progress('Loading registered '+name,0,total);
      for(;;){
        const {done,value}=await reader.read();
        if(done)break;
        if(!value||value.byteLength>total-offset)throw new Error('Registered '+name+' exceeds declared size');
        bytes.set(value,offset);offset+=value.byteLength;
        progress('Loading registered '+name,offset,total);
      }
      if(offset!==total)throw new Error('Registered '+name+' is incomplete');
      return bytes;
    }finally{await reader.cancel().catch(()=>{});reader.releaseLock();}
  };
  const [binary,metadata]=await Promise.all([read('binary',256*1024*1024),read('metadata',64*1024*1024)]);
  return {binary,metadata,versionHead:new Uint8Array(0)};
}
