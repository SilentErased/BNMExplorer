# █▀▀▄ █▄  █ █▄ ▄█ █▀▀▀ ▄  ▄ ▄▄▄  █  ▄▄  ▄ ▄▄  ▄▄  ▄ ▄▄
# █▀▀▄ █ ▀▄█ █ ▀ █ █▀▀   ██  █  █ █ █  █ █▀   █▀▀▀ █▀
# ▀▀▀  ▀   ▀ ▀   ▀ ▀▀▀▀ ▀  ▀ █▀▀  ▀  ▀▀  ▀     ▀▀▀ ▀
#                            ▀
#
#                      ./device.py
#     Measure scenes and test the local Android app

import argparse,json,statistics,time
from pathlib import Path
from urllib.parse import urlencode
from urllib.request import Request,urlopen
parser=argparse.ArgumentParser()
parser.add_argument('mode',choices=['baseline','branch','runtime','metadata'])
parser.add_argument('--component')
parser.add_argument('--dictionary')
parser.add_argument('--count',type=int)
parser.add_argument('--photon',action='store_true')
args=parser.parse_args()
def request(path,body=None,**params):
    url='http://127.0.0.1:4192/api/'+path+'?'+urlencode(params)
    data=None if body is None else json.dumps(body,separators=(',',':')).encode()
    with urlopen(Request(url,data=data,headers={'Content-Type':'application/json'}),timeout=65) as r:
        raw=r.read()
        result=json.loads(raw)
        if isinstance(result,dict) and (result.get('error') or result.get('ok') is False):
            raise RuntimeError(result)
        return result,len(raw)
def get(path,**params):
    return request(path,**params)[0]
if args.mode in ('baseline','branch'):
    times=[]
    for i in range(6):
        start=time.monotonic()
        if args.mode=='baseline':
            rows,size=request('scene',refresh=1)
            assert isinstance(rows,list)
        else:
            rows=[]
            page={}
            size=0
            while page is not None and len(rows)<128:
                result,n=request('scene/branch',parent=0,**page)
                size+=n
                rows.extend(result['nodes'])
                page=result['next']
        elapsed=(time.monotonic()-start)*1000
        if i: times.append(elapsed)
        print(i,round(elapsed,2),'ms',len(rows),'rows',size,'bytes')
    print('median ms',statistics.median(times))
    start=time.monotonic()
    request('scene/dump/start',{})
    while time.monotonic()-start<180:
        status=get('scene/dump/status')
        if status.get('done'):
            print('dump seconds',round(time.monotonic()-start,3),status)
            break
        time.sleep(0.1)
    else:
        request('scene/dump/cancel',{})
        raise TimeoutError('No completed dump in 180 seconds')
elif args.mode=='runtime':
    code=Path(__file__).with_name('runtime.lua').read_text(encoding='utf8')
    result=request('lua/exec',{'code':code})[0]
    print(result)
    assert 'runtime checks passed' in result['output']
else:
    tasks=get('lua/tasks')
    assert tasks['runtime_ready'] and isinstance(tasks['tasks'],list)
    a='PhotonUnityNetworking' if args.photon else 'UnityEngine.CoreModule'
    ns='Photon.Pun' if args.photon else 'UnityEngine'
    name='PhotonNetwork' if args.photon else 'Camera'
    for suffix in ('','.dll'):
        detail=get('class',a=a+suffix,ns=ns,n=name)
        assert detail['name']==name
        assert all('static' in f and 'val' in f for f in detail['fields']+detail['props'])
        if args.photon:
            assert detail['static']
            client=next(f for f in detail['fields'] if f['name']=='NetworkingClient')
            print('NetworkingClient non-null',client['val'] is not None)
            assert client['static'] and client['val']
            result=request('invoke',{'asm':a+suffix,'ns':ns,'cls':name,'static':True,'method':'get_NetworkClientState','args':[]})[0]
            print('enum',int(result['value']))
    cursor='0'
    seen=set()
    found=False
    while cursor is not None:
        assert cursor not in seen
        seen.add(cursor)
        result=get('allclasses',q=name,a=a,cursor=cursor,limit=2)
        assert len(result['items'])<=2
        found=found or any(item['name']==name and item['ns']==ns for item in result['items'])
        cursor=result['next_cursor']
    assert found
    if args.component:
        info=get('object/info',addr=args.component,fields=1)
        assert info['fields'] and 'props' in info
    if args.dictionary:
        result=get('collection',addr=args.dictionary)
        assert result['kind']=='Dictionary' and not result['truncated']
        assert len(result['items'])==result['count']==args.count
    print('metadata checks passed')
