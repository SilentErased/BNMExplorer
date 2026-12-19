# █▀▀▄ █▄  █ █▄ ▄█ █▀▀▀ ▄  ▄ ▄▄▄  █  ▄▄  ▄ ▄▄  ▄▄  ▄ ▄▄
# █▀▀▄ █ ▀▄█ █ ▀ █ █▀▀   ██  █  █ █ █  █ █▀   █▀▀▀ █▀
# ▀▀▀  ▀   ▀ ▀   ▀ ▀▀▀▀ ▀  ▀ █▀▀  ▀  ▀▀  ▀     ▀▀▀ ▀
#                            ▀
#
#                        ./web.py
#          Build browser fixtures for port 4192

from pathlib import Path
import re,sys
root=Path(__file__).resolve().parents[1]
src=(root/'BNMExplorerDEBUG/app/src/main/cpp/explorer/explorer_html.cpp').read_text(encoding='utf8')
page='12'.join(re.findall(r'R"HTML\((.*?)\)HTML"',src,re.S))
test=(root/'tests/web.js').read_text(encoding='utf8')
before,after=test.split('async function exercise(){')
page=page.replace('<script>', '<script>'+before+'</script><script>',1)
page=page.replace('</body>','<script>async function exercise(){'+after+'</script></body>')
Path(sys.argv[1]).write_text(page,encoding='utf8')
