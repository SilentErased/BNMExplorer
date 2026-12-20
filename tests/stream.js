/*
█▀▀▄ █▄  █ █▄ ▄█ █▀▀▀ ▄  ▄ ▄▄▄  █  ▄▄  ▄ ▄▄  ▄▄  ▄ ▄▄
█▀▀▄ █ ▀▄█ █ ▀ █ █▀▀   ██  █  █ █ █  █ █▀   █▀▀▀ █▀
▀▀▀  ▀   ▀ ▀   ▀ ▀▀▀▀ ▀  ▀ █▀▀  ▀  ▀▀  ▀     ▀▀▀ ▀
                           ▀

                     ./stream.js
             Check Signal packet framing
*/

const assert=require('node:assert/strict')
const fs=require('node:fs')
const root='BNMExplorerDEBUG/app/src/main/cpp/explorer/'
async function test(name){
  const source=fs.readFileSync(root+name,'utf8')
  const start=source.indexOf('async function signal_video_loop()')
  const end=source.indexOf('signal_frame_loop_running=false;',start)
  const loop=source.slice(start,source.indexOf('}',end)+1)
  const frames=[]
  for(let n=1;n<=5;n++){
    const buf=Buffer.alloc(44+30000*n,n)
    buf.write('SGN1')
    buf[4]=1
    buf[5]=n===1?1:0
    buf[7]=4
    buf.writeBigUInt64LE(BigInt(n),8)
    buf.writeBigUInt64LE(BigInt(n*100),16)
    buf.writeUInt32LE(640,28)
    buf.writeUInt32LE(360,32)
    buf.writeUInt32LE(buf.length-44,36)
    buf.write('test',40)
    frames.push(buf)
  }
  const bytes=Buffer.concat(frames)
  const decoded=[]
  let pos=0
  const run=new Function('bytes','decoded',`
    let signal_active=true,signal_abort,signal_frame_id,signal_frame_loop_running=false
    const document={hidden:false}
    const window={VideoDecoder:class{},EncodedVideoChunk:class{},isSecureContext:true}
    let pos=0
    const fetch=async()=>({ok:true,body:{getReader:()=>({
      read:async()=>{
        if(pos>=bytes.length){signal_active=false;return {done:true}}
        const size=pos===0?13:pos===13?110000:8191
        const value=bytes.subarray(pos,pos+size)
        pos+=value.length
        return {value}
      },cancel:async()=>{},releaseLock:()=>{}
    })}})
    const signal_update_status=()=>{}
    const signal_read_u64=(view,off)=>Number(view.getBigUint64(off,true))
    const signal_decode_packet=async(c,w,h,t,k,d,p)=>decoded.push([c,w,h,t,p.length,p[0],p[p.length-1]])
    ${loop}
    return signal_video_loop()
  `)
  await run(bytes,decoded)
  assert.deepEqual(decoded,frames.map((_,i)=>['test',640,360,(i+1)*100,30000*(i+1),i+1,i+1]))
  console.log('PASS',name)
}
Promise.all(['lua_web.hpp','explorer_html.cpp'].map(test)).catch(e=>{console.error(e);process.exitCode=1})
