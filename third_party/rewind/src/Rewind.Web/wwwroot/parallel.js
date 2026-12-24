export function worker_count(data,device){
  if(typeof Worker==='undefined')return 1;
  if(Number.isInteger(data.workers)&&data.workers>0)return Math.min(128,data.workers);
  const mobile=/Android|Mobile|Quest/i.test(device.userAgent);
  const cores=device.hardwareConcurrency||2;
  const limit=mobile?2:device.deviceMemory&&device.deviceMemory<=4?4:16;
  return Math.max(1,Math.min(limit,cores-1));
}

export function source_plan(assemblies,weights,count,counts={}){
  const groups=Array.from({length:count},()=>[]),loads=new Float64Array(count);
  const entries=Object.entries(assemblies).map(([file,name])=>({file,name,weight:Math.max(1,weights[file]||1)}));
  const target=Math.max(1,entries.reduce((sum,e)=>sum+e.weight,0)/count);
  const tasks=entries.flatMap(({file,name,weight})=>{
    const parts=Math.min(count,Math.max(1,counts[file]||count),Math.max(1,Math.ceil(weight/target)));
    return Array.from({length:parts},(_,index)=>({file,name,count:parts,index,weight:weight/parts}));
  }).sort((a,b)=>b.weight-a.weight);
  for(const {weight,...task} of tasks){
    const worker=loads.indexOf(Math.min(...loads));
    groups[worker].push(task);
    loads[worker]+=weight;
  }
  return groups;
}

export function combine_summary(parts,elapsed,source_parts=null,method_shards=false){
  if(!parts.length)throw Error('Incomplete recovery');
  const summary={...parts[0].summary};
  const totals=['ordinary_methods','ordinary_gap_free','ordinary_with_gaps','ordinary_stubs','generic_shared','generic_gap_free','generic_with_gaps'];
  for(const field of totals)summary[field]=parts.reduce((sum,p)=>sum+(p.summary[field]||0),0);
  if(parts.some(p=>p.summary.key!==summary.key||p.summary.runtime_helpers!==summary.runtime_helpers))throw Error('Incomplete recovery');
  if(parts.some(part=>part.summary.method_set!==summary.method_set||part.summary.planned_methods!==summary.planned_methods))throw Error('Different method sets across workers');
  if(summary.planned_methods!==undefined&&summary.ordinary_methods+summary.generic_shared!==summary.planned_methods)throw Error('Incomplete method set');
  summary.assemblies_written=method_shards?parts[0].summary.assemblies_written:parts.reduce((sum,p)=>sum+(p.summary.assemblies_written||0),0);
  summary.source_types=(source_parts||parts).reduce((sum,p)=>sum+(p.summary.source_types||0),0);
  summary.source_pointer_fallbacks=(source_parts||parts).reduce((sum,p)=>sum+(p.summary.source_pointer_fallbacks||0),0);
  summary.source_types_with_errors=(source_parts||parts).reduce((sum,p)=>sum+(p.summary.source_types_with_errors||0),0);
  if(!summary.source_types)throw Error('Incomplete recovery');
  const source_records=source_parts||parts;
  if(source_records.some(p=>Number.isSafeInteger(p.summary.source_expected)&&p.summary.source_types!==p.summary.source_expected))throw Error('Incomplete C# source output');
  summary.source_expected=source_records.reduce((sum,p)=>sum+(p.summary.source_expected??p.summary.source_types??0),0);
  summary.workers=parts.length;
  summary.stage_totals={};
  for(const part of parts)for(const [name,value] of Object.entries(part.summary.stage_totals||{})){
    if(/^[a-z_]+_(ms|calls)$/.test(name)&&Number.isFinite(value))summary.stage_totals[name]=Math.round(((summary.stage_totals[name]||0)+value)*100)/100;
  }
  summary.worker_methods=parts.map(p=>(p.summary.ordinary_methods||0)+(p.summary.generic_shared||0));
  summary.stolen_methods=parts.reduce((n,p)=>n+(p.summary.stolen_methods||0),0);
  summary.slow_methods=parts.flatMap((p,i)=>(p.summary.slow_methods||[]).map(sample=>({...sample,worker:i+1}))).sort((a,b)=>b.elapsed_ms-a.elapsed_ms||a.method_id-b.method_id).slice(0,100);
  delete summary.assigned_ids;
  summary.worker_timings=parts.map(p=>p.summary.timings);
  summary.source_worker_timings=source_parts?.map(p=>p.summary.source_ms)||[];
  summary.timings={parallel_wall_ms:Math.round(elapsed)};
  delete summary.emitted_tokens;
  delete summary.source_assemblies;
  delete summary.source_weights;
  delete summary.source_counts;
  return JSON.stringify(summary,null,2);
}

export function aggregate_progress(records,count,phases,completed_phase=null){
  for(const phase of phases){
    const entries=records.map(record=>record?.[phase]);
    const known=entries.filter(Boolean);
    if(!known.length)continue;
    if(phase!==completed_phase&&known.length===count&&known.every(entry=>entry.done===entry.total))continue;
    const message=phase.replaceAll('_',' ')+' · '+known.length+'/'+count+' workers';
    if(known.length!==count)return {phase,message};
    const done=known.reduce((n,e)=>n+e.done,0),total=known.reduce((n,e)=>n+e.total,0);
    return {phase,message:message+' · '+done+'/'+total,done,total};
  }
  return null;
}

export function join_archives(archives,as_blob=false){
  const local=[],directories=[],names=new Set(),decoder=new TextDecoder('utf-8',{fatal:true});
  let offset=0,length=0;
  for(const bytes of archives){
    const view=new DataView(bytes.buffer,bytes.byteOffset,bytes.byteLength);
    let end=bytes.length-22;
    if(end<0||view.getUint32(end,true)!==0x06054b50)throw Error('Invalid worker archive');
    let count=view.getUint16(end+10,true);
    const start=view.getUint32(end+16,true),size=view.getUint32(end+12,true);
    if(count===65535&&end>=76&&view.getUint32(end-20,true)===0x07064b50){
      end-=76;
      if(view.getUint32(end,true)!==0x06064b50||view.getBigUint64(end+64,true)!==BigInt(end)||
        view.getBigUint64(end+40,true)!==BigInt(size)||view.getBigUint64(end+48,true)!==BigInt(start))throw Error('Invalid ZIP64 directory');
      count=Number(view.getBigUint64(end+32,true));
    }
    if(count>size/46||start+size!==end)throw Error('Unsupported worker directory');
    const directory=Uint8Array.from(bytes.subarray(start,end)),directory_view=new DataView(directory.buffer,directory.byteOffset,directory.byteLength);
    let pos=start;
    for(let i=0;i<count;i++){
      if(pos+46>end||view.getUint32(pos,true)!==0x02014b50)throw Error('Invalid worker entry');
      const size=view.getUint16(pos+28,true),at=view.getUint32(pos+42,true);
      const next=pos+46+size+view.getUint16(pos+30,true)+view.getUint16(pos+32,true);
      if(next>end||at+30>start||view.getUint32(at,true)!==0x04034b50)throw Error('Invalid worker offset');
      const name=decoder.decode(bytes.subarray(pos+46,pos+46+size));
      const key=name.toLowerCase();
      if(names.has(key))throw Error('Duplicate output file');
      names.add(key);
      directory_view.setUint32(pos-start+42,offset+at,true);
      pos=next;
    }
    if(pos!==end)throw Error('Incomplete worker directory');
    local.push(bytes.subarray(0,start));
    directories.push(directory);
    offset+=start;
    length+=end-start;
  }
  if(offset+length>=0xffffffff)throw Error('Archive exceeds 4 GiB');
  const extra=names.size>=65535?76:0;
  const footer=new Uint8Array(extra+22);
  if(extra){
    const wide=new DataView(footer.buffer);
    wide.setUint32(0,0x06064b50,true);
    wide.setUint32(4,44,true);
    wide.setUint16(12,45,true);
    wide.setUint16(14,45,true);
    wide.setUint32(24,names.size,true);
    wide.setUint32(32,names.size,true);
    wide.setUint32(40,length,true);
    wide.setUint32(48,offset,true);
    wide.setUint32(56,0x07064b50,true);
    wide.setUint32(64,offset+length,true);
    wide.setUint32(72,1,true);
  }
  const tail=new DataView(footer.buffer,extra);
  tail.setUint32(0,0x06054b50,true);
  tail.setUint16(8,Math.min(names.size,65535),true);
  tail.setUint16(10,Math.min(names.size,65535),true);
  tail.setUint32(12,length,true);
  tail.setUint32(16,offset,true);
  const chunks=[...local,...directories,footer];
  if(as_blob)return new Blob(chunks,{type:'application/zip'});
  const result=new Uint8Array(offset+length+footer.length);
  let pos=0;
  for(const chunk of chunks){result.set(chunk,pos);pos+=chunk.length;}
  return result;
}
