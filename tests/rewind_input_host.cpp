#include "../BNMExplorerDEBUG/app/src/main/cpp/explorer/rewind_input.hpp"
#include <cassert>
#include <array>
#include <filesystem>
#include <fstream>
#include <unistd.h>

int main() {
    assert(rewind_input_local("127.0.0.1","127.0.0.1:4192",""));
    assert(rewind_input_local("::1","localhost:4192","http://localhost:4192"));
    assert(!rewind_input_local("192.168.1.3","localhost:4192",""));
    assert(!rewind_input_local("127.0.0.1","other.example:4192",""));
    assert(!rewind_input_local("127.0.0.1","localhost:4192","http://other.example"));
    assert(!rewind_input_local("127.0.0.1","localhost:65536",""));
    assert(!rewind_input_local("127.0.0.1","localhost:",""));
    char pattern[] = "/tmp/rewind_input_test_XXXXXX";
    const auto directory = std::filesystem::path(mkdtemp(pattern));
    const auto binary = directory / "binary";
    const auto metadata = directory / "metadata";
    std::array<unsigned char,64> elf{};
    elf[0]=0x7f;elf[1]='E';elf[2]='L';elf[3]='F';elf[4]=2;elf[5]=1;elf[18]=183;
    std::array<unsigned char,16> magic{0xaf,0x1b,0xb1,0xfa};
    std::ofstream(binary,std::ios::binary).write(reinterpret_cast<char*>(elf.data()),elf.size());
    std::ofstream(metadata,std::ios::binary).write(reinterpret_cast<char*>(magic.data()),magic.size());
    assert(!rewind_input_current());
    assert(!bnm_rewind_register_files(binary.c_str(), metadata.c_str(), "bad version"));
    assert(bnm_rewind_register_files(binary.c_str(), metadata.c_str(), "2021.3.21f1"));
    const auto first=rewind_input_current();
    assert(first && first->version=="2021.3.21f1" && first->generation.size()==32);
    assert(bnm_rewind_register_files(binary.c_str(), metadata.c_str(), "6000.0.1f1"));
    const auto second=rewind_input_current();
    assert(second->generation!=first->generation);
    std::filesystem::create_symlink(binary,directory/"link");
    assert(!bnm_rewind_register_files((directory/"link").c_str(),metadata.c_str(),"2021.3.21f1"));
    std::filesystem::remove_all(directory);
    std::array<char,64> data{};
    assert(first->binary->read(0,data.data(),data.size()));
    assert(data[1]=='E');
    assert(!first->binary->read(1,data.data(),data.size()));
    bnm_rewind_unregister_files();
    assert(!rewind_input_current());
    assert(second->metadata->read(0,data.data(),16));
}
