import os
import re
import json
import subprocess
import tempfile
from pathlib import Path

root = Path(__file__).resolve().parents[1]
src = root / 'BNMExplorerDEBUG/app/src/main/cpp/explorer'
html = (src / 'explorer_html.cpp').read_text()
assemble = html[html.index('function native_assemble'):html.index('function native_preview')]
cases = [
    'nop', 'ret', 'ret x7', 'br x8', 'blr x12', 'mov x4, x9', 'mov w1, #42',
    'movk x0, #4095, lsl #48', 'add x1, x0, #4', 'add sp, sp, #16', 'sub sp, sp, #32',
    'adds x0, x4, x6', 'subs w0, w2, #17', 'cmp w3, #1', 'cmn x4, x5',
    'and w3, w2, w1', 'orr x4, x5, x6', 'eor x5, x6, x7', 'ldr x1, [sp, #24]',
    'str w0, [x1, #4]', 'ldrh w4, [x1, #2]', 'strb w0, [x2, #1]', 'ldrb w2, [x3]',
    'b 0x4', 'bl 0x4', 'b.eq 0x8', 'cbz x4, 0x8', 'cbnz w1, 0x4', 'tbz w7, #31, 0x4', 'tbnz x3, #34, 0x4',
    'stp x29, x30, [sp, #-16]!', 'ldp x29, x30, [sp], #16', 'stp w1, w2, [x5, #8]',
    'madd w1, w2, w3, w4', 'msub x8, x12, x1, x2', 'csel x0, x7, x11, eq',
    'fadd s1, s2, s3','fmul d0, d1, d2','fsub s4, s5, s6','fdiv d11, d20, d31',
    'sturh w4, [x0, #-2]', 'ldur x0, [x1, #-8]', 'sturb w1, [x2, #255]'
]
invalid = ['add x0, w1, #4', 'b 0x3', 'ldr x1, [x2, #5]', 'mov w0, #65536', 'nop x1',
           'b 0x8000000', 'b.eq 0x100000', 'movk w1, #1, lsl #32', 'ret x31', 'bad', 'nop;'*9, 'tbnz w3, #32, 0x4', 'ldp x0, x0, [sp]', 'stp x1, x2, [x2, #8]!', 'fadd d1, s2, d3', 'stur x0, [x1, #256]']
def run(*args, data=''):
    return subprocess.run(args, input=data, text=True, capture_output=True, check=True).stdout

with tempfile.TemporaryDirectory() as work:
    base = Path(work)
    mc = os.environ.get('LLVM_MC','llvm-mc')
    objdump = os.environ.get('LLVM_OBJDUMP','llvm-objdump')
    script = assemble + '''
const cases = JSON.parse(process.argv[1]);
const invalid = JSON.parse(process.argv[2]);
for(const line of invalid){
  let rejected=false;
  try{native_assemble(line,'0x0')}catch{rejected=true}
  if(!rejected)throw Error(line);
}
if(native_assemble('start: nop; b start','0x100000000')!=='1F 20 03 D5 FF FF FF 17')throw Error('label');
console.log(JSON.stringify(cases.map(line=>native_assemble(line,'0x0'))));
'''
    js = json.loads(run('node','-e',script,json.dumps(cases),json.dumps(invalid)))
    extra = ['str d14, [sp, #-128]!', 'ldr d14, [sp], #128', 'str s3, [x2], #-12', 'ldr s7, [x3, #16]!', 'ldur d1, [x0, #-8]', 'stur d1, [sp, #-8]', 'mov v8.16b, v0.16b', 'mov v31.8b, v23.8b', 'fsqrt s12, s12', 'fsqrt d0, d31', 'fcmp d19, d7', 'fcmp s12, s0', 'fcmp s16, #0.0', 'stp d15, d14, [sp, #-80]!', 'stp d11, d10, [sp, #16]', 'ldp d15, d14, [sp], #80', 'stp s0, s31, [x1, #-8]', 'ldp q31, q0, [sp, #32]', 'ldnp d3, d8, [x19]', 'ldrsb x2, [x4, #1]', 'add x1, x2, x3, asr #3','ldrsw x5, [x10, #8]', 'ldrsb w2, [sp, #3]']
    words = []
    for i,line in enumerate(cases+extra):
        obj = base/'sample.o'
        run(mc,'-triple=aarch64','-filetype=obj','-o',obj,data=line+'\n')
        output = run(objdump,'-d','--no-print-imm-hex',obj)
        match = re.search(r'^\s*0:\s+([0-9a-f]{8})\s+(.+)$', output, re.M)
        word, text = match.groups()
        if i<len(js):
            assert bytes.fromhex(js[i])==bytes.fromhex(word)[::-1], (line,word,js[i])
        words.append((word,text.split('//')[0].split(' <')[0]))
    source = base/'fixture.cpp'
    source.write_text(r'''
#include <iostream>
#include "arm64_decode.hpp"
int main(){
    uint32_t word;
    while(std::cin>>std::hex>>word)
        std::cout<<arm64_decode::arm64_format_instruction(arm64_decode::arm64_decode_instruction(word,0))<<"\n";
}
''')
    run('g++','-std=c++20','-I',src,source,'-o',base/'fixture')
    decoded = run(base/'fixture',data='\n'.join(w for w,_ in words)).splitlines()
    def normalize(text):
        text = re.sub(r'0x[0-9a-f]+',lambda m:str(int(m[0],16)),text.lower())
        return re.sub(r'\s+','',text.replace('ret x30','ret').replace('movz ','mov '))
    errors = [(expected,actual) for (_,expected),actual in zip(words,decoded,strict=True) if normalize(expected)!=normalize(actual)]
    assert not errors,errors
    print(len(js),'encodings,',len(decoded),'decoded instructions,',len(invalid),'rejections passed')
