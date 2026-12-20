/*
█▀▀▄ █▄  █ █▄ ▄█ █▀▀▀ ▄  ▄ ▄▄▄  █  ▄▄  ▄ ▄▄  ▄▄  ▄ ▄▄
█▀▀▄ █ ▀▄█ █ ▀ █ █▀▀   ██  █  █ █ █  █ █▀   █▀▀▀ █▀
▀▀▀  ▀   ▀ ▀   ▀ ▀▀▀▀ ▀  ▀ █▀▀  ▀  ▀▀  ▀     ▀▀▀ ▀
                           ▀

                      ./docs.js
        Build or navigate the LuaBNM reference
*/

if(matchMedia('(prefers-color-scheme: light)').matches)document.documentElement.classList.add('light')
const by_id=id=>document.getElementById(id)
const side=by_id('side'),menu=by_id('menu_btn'),search=by_id('search'),results=by_id('search_results')
const links=document.querySelectorAll('aside a, nav a')
function toggle_menu(open){
  side.classList.toggle('open',open)
  menu.setAttribute('aria-expanded',String(open))
}
function route(){
  const requested=location.hash.slice(1)
  if(requested==='root')return
  const target=by_id(requested)
  const page=target&&target.tagName==='ARTICLE'?target:by_id('home')
  const tab=page.id.split('/')[0]
  document.querySelectorAll('article').forEach(el=>el.hidden=el!==page)
  document.querySelectorAll('[data-tab]').forEach(el=>el.hidden=tab!=='home'&&el.dataset.tab!==tab)
  links.forEach(a=>{
    const active=a.closest('nav')?a.hash.split('/')[0]==='#'+tab:a.hash==='#'+page.id
    if(active)a.setAttribute('aria-current','page')
    else a.removeAttribute('aria-current')
    if(active&&a.closest('details')){
      a.closest('details').open=true
      side.scrollTop=a.offsetTop-side.clientHeight/3
    }
  })
  document.title=page.querySelector('h1').textContent+' · LuaBNM'
  by_id('root').scrollTop=0
  results.hidden=true
  toggle_menu(false)
}
menu.onclick=()=>toggle_menu(!side.classList.contains('open'))
by_id('theme_btn').onclick=()=>document.documentElement.classList.toggle('light')
window.addEventListener('hashchange',route)
document.addEventListener('click',async e=>{
  if(e.target.closest('.skip')){e.preventDefault();by_id('root').focus();return}
  if(!e.target.closest('.query')||e.target.closest('a'))results.hidden=true
  if(e.target.closest('a'))toggle_menu(false)
  const btn=e.target.closest('[data-copy]')
  if(!btn)return
  try{await navigator.clipboard.writeText(btn.nextSibling.textContent);btn.textContent='Copied'}
  catch{const range=document.createRange();range.selectNodeContents(btn.nextSibling);getSelection().removeAllRanges();getSelection().addRange(range);btn.textContent='Selected'}
  setTimeout(()=>btn.textContent='Copy',1500)
})
let index,request=0
search.oninput=async()=>{
  const ticket=++request
  if(!index)index=fetch('assets/search.json').then(r=>r.json()).catch(()=>Array.from(document.querySelectorAll('aside a'),a=>[a.hash.slice(1),a.textContent,by_id(a.hash.slice(1)).querySelector('.sig')?.textContent||''])).then(rows=>rows.map(item=>[item,item.join(' ').toLowerCase()]))
  const items=await index,q=search.value.toLowerCase().trim()
  if(ticket!==request)return
  results.textContent=''
  results.hidden=!q
  if(!q)return
  for(const [[id,t,s,g],haystack] of items){
    if(!haystack.includes(q))continue
    const a=document.createElement('a')
    a.href='#'+id
    a.textContent=(g?g+' / ':'')+t
    results.append(a)
    if(results.childElementCount===20)break
  }
  if(!results.children.length)results.textContent='No matching functions'
}
document.addEventListener('keydown',e=>{
  if(e.key==='Escape'){toggle_menu(false);results.hidden=true;search.blur()}
  if(e.key==='/'&&e.target!==search){e.preventDefault();search.focus()}
  if(e.target===search&&e.key==='Enter'&&!results.hidden&&results.firstElementChild)results.firstElementChild.click()
})
route()
if(location.protocol.startsWith('http')){
  const api='https://api.github.com/repos/SilentErased/BNMExplorer'
  fetch(api).then(r=>r.json()).then(r=>{
    if(r.stargazers_count!=null)by_id('stars').textContent='★ '+r.stargazers_count
    if(r.license)by_id('license').textContent=r.license.spdx_id
  }).catch(()=>{})
  fetch(api+'/releases/latest').then(r=>r.json()).then(r=>{if(r.tag_name)by_id('release').textContent=r.tag_name}).catch(()=>{})
}
