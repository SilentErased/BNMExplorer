import json
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
src = root / 'BNMExplorerDEBUG/app/src/main/cpp/explorer'
api = root / 'docs/api'
reference = json.loads((api / 'reference.json').read_text())
fixture = r'''
#include "lua_docs.hpp"
#include "lua_docs.hpp"
#include <iostream>
int main(int argc, char** argv) {
    if (argc != 2) return 2;
    const char* text = lua_topic(std::string(argv[1]));
    if (!text) return 3;
    std::cout << text;
}
'''
lookups = {}
for groups in reference.values():
    for group in groups:
        topic = group['topic']
        for alias in [topic, *(item['id'] for item in group['items'])]:
            assert lookups.setdefault(alias, topic) == topic, (alias, topic)
with tempfile.TemporaryDirectory() as temp:
    temp = Path(temp)
    test = temp / 'check.cpp'
    executable = temp / 'check'
    test.write_text(fixture)
    subprocess.run(['g++', '-std=c++20', '-I' + str(src), str(test), str(src / 'lua_docs.cpp'),
                    '-o', str(executable)], check=True)
    for alias, topic in lookups.items():
        assert subprocess.check_output([executable, alias]) == (api / (topic + '.md')).read_bytes(), (alias, topic)
    index_bytes = (root / 'docs/llms.txt').read_bytes()
    for alias in ['', 'index']:
        assert index_bytes.startswith(subprocess.check_output([executable, alias]))
    for alias in ['unknown-topic', 'Audio', 'audio ', '../audio']:
        assert subprocess.run([executable, alias], capture_output=True).returncode == 3, alias

print(len(lookups), 'compiled topic and alias lookups passed')
