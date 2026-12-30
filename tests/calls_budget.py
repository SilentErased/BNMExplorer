from pathlib import Path
import tempfile
import subprocess

root=Path(__file__).resolve().parents[1]
src=root/'BNMExplorerDEBUG/app/src/main/cpp/explorer'
with tempfile.TemporaryDirectory() as work:
    base=Path(work)
    code=base/'budget.cpp'
    code.write_text(r'''
#include "calls_capture.hpp"
#include <cassert>
#include <array>
#include <iostream>
#include <algorithm>
#include <thread>
#include <vector>

using namespace calls_capture;

struct previous {
    int64_t due{};
    int64_t start[304]{};
    int used[304]{};
    bool admit_hit(int id,int64_t time){
        if(time-start[id]>=1000){
            start[id]=time;
            used[id]=0;
        }
        if(used[id]>=100||due>time*1000)return false;
        due=std::max(due,time*1000-19*1250)+1250;
        ++used[id];
        return true;
    }
};

int main(){
    scene_schedule delay(50,10,false);
    for(int t=50;t<10050;++t)assert(delay.waiting(t));
    assert(!delay.waiting(10050)&&!delay.entry_timer()&&!delay.finish_setup(10051));
    scene_schedule mute(50,10,true);
    assert(!mute.waiting(50)&&mute.entry_timer()==-1);
    assert(mute.finish_setup(15000)==25000);
    assert(!mute.entry_timer()&&!mute.finish_setup(30000));
    scene_schedule immediate(30,0,true);
    assert(!immediate.waiting(30)&&!immediate.entry_timer());
    auto sample_rate=[](int limit){
        meter busy;
        std::atomic<int64_t> clock{};
        int recorded=0;
        for(int tick=0;tick<600;++tick){
            const auto time=1000+tick*1000/60;
            for(int call=0;call<7;++call){
                if(admit(busy,clock,time,limit,1200)==decision::accept){
                    ++recorded;
                    busy.last_record_ms=time;
                }
            }
        }
        assert(recorded+busy.method_drops==4200);
        return recorded;
    };
    const int low=sample_rate(200),high=sample_rate(300);
    assert(high>low && high<=3030);
    std::cout<<"4200 hot hits: "<<low<<" at 200/s, "<<high<<" at 300/s\n";
    std::array<meter,304> methods;
    std::atomic<int64_t> global{};
    previous old;
    int hits=0,old_count=0,new_count=0;
    int before[304]{},after[304]{};
    for(int frame=0;frame<900;++frame){
        int64_t time=1000+frame*1000/30;
        auto hit=[&](int id){
            ++hits;
            if(old.admit_hit(id,time)){
                ++old_count;
                ++before[id];
            }
            if(admit(methods[id],global,time,300,1200)==decision::accept){
                methods[id].last_record_ms=time;
                ++new_count;
                ++after[id];
            }
        };
        for(int id=0;id<8;++id)for(int repeat=0;repeat<6;++repeat)hit(id);
        for(int slot=0;slot<8;++slot)hit(8+(frame*8+slot)%296);
    }
    auto coverage=[](int* samples){return 304-std::count(samples,samples+304,0);};
    std::cout<<hits<<" offered, "<<old_count<<" old, "<<new_count<<" new, distinct "<<coverage(before)<<" -> "<<coverage(after)<<"\n";
    assert(new_count>old_count && new_count<=30*1200+120 && coverage(after)==304);
    uint64_t rejected=0;
    for(auto& method:methods)rejected+=method.method_drops+method.global_drops;
    assert(rejected+new_count==hits);
    meter shared;
    std::atomic<int> accepted{};
    std::vector<std::thread> threads;
    global=0;
    for(int i=0;i<8;i++)threads.emplace_back([&]{
        for(int n=0;n<10000;n++)if(admit(shared,global,5000,300,1200)==decision::accept)++accepted;
    });
    for(auto& thread:threads)thread.join();
    assert(accepted==30 && shared.method_drops==79970);
    shared.clear();
    assert(!shared.method_drops && !shared.next_us);
    global=0;
    shared.last_record_ms=4999;
    for(int n=0;n<90;++n)assert(admit(shared,global,5000,0,1200)==decision::accept);
    assert(admit(shared,global,5000,0,1200)==decision::total_limit);
    meter quiet;
    assert(admit(quiet,global,5000,0,1200)==decision::accept);
    assert(admit(quiet,global,5000,0,0)==decision::accept);
    std::cout<<"Concurrent cap, loss accounting, reset, priority and unlimited checks passed\n";
}
''')
    subprocess.run(['g++','-std=c++20','-O2','-pthread','-fsanitize=undefined','-fno-sanitize-recover=all','-I',src,src/'calls_capture.cpp',code,'-o',base/'test'],check=True)
    subprocess.run([base/'test'],check=True)
