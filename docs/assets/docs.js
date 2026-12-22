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
const root=by_id('root')
const side=by_id('side')
const menu=by_id('menu_btn')
const search=by_id('search')
const results=by_id('search_results')
const search_status=by_id('search_status')
const outline=by_id('page_outline')
const outline_links=by_id('outline_links')
const theme_button=by_id('theme_btn')
const system_theme=matchMedia('(prefers-color-scheme: dark)')
const desktop=matchMedia('(min-width: 850px)')
const pages=[...root.querySelectorAll('article')]
const nav_links=[...side.querySelectorAll('a'),...by_id('tabs').querySelectorAll('a[href^="#"]')]
const tab_sections=side.querySelectorAll('[data-tab]')
let search_index
let request=0
let manual_theme

try{manual_theme=localStorage.getItem('bnm_docs_theme')}
catch{}

function set_theme(dark){
  document.documentElement.classList.toggle('dark',dark)
  theme_button.setAttribute('aria-pressed',String(dark))
  theme_button.querySelector('.symbol').textContent=dark?'light_mode':'dark_mode'
}

function toggle_menu(open,return_focus=false){
  const show=open&&!desktop.matches
  side.classList.toggle('open',show)
  menu.setAttribute('aria-expanded',String(show))
  root.inert=show
  if(return_focus)menu.focus()
}

function close_search(){
  request++
  results.hidden=true
  search_status.textContent=''
}

function set_outline(page){
  const headings=[...page.querySelectorAll('h2,h3')]
  const items=headings.map(heading=>{
    const jump=document.createElement('button')
    jump.type='button'
    jump.textContent=heading.textContent
    jump.addEventListener('click',()=>{
      heading.tabIndex=-1
      heading.scrollIntoView({block:'start'})
      heading.focus({preventScroll:true})
    })
    return jump
  })
  outline_links.replaceChildren(...items)
  outline.hidden=items.length===0
}

function route(event){
  const requested=location.hash.slice(1)
  if(requested==='root')return
  const target=by_id(requested)
  const page=target&&target.matches('article')?target:by_id('home')
  const tab=page.id.split('/')[0]
  pages.forEach(item=>item.hidden=item!==page)
  tab_sections.forEach(item=>item.hidden=tab!=='home'&&item.dataset.tab!==tab)
  let active_topic
  nav_links.forEach(link=>{
    const is_topic=side.contains(link)
    const active=is_topic?link.hash==='#'+page.id:link.hash.split('/')[0]==='#'+tab
    if(active)link.setAttribute('aria-current','page')
    else link.removeAttribute('aria-current')
    if(active&&is_topic){
      link.closest('details').open=true
      active_topic=link
    }
  })
  if(active_topic&&desktop.matches){
    const scroller=side.parentElement
    const diff=active_topic.getBoundingClientRect().top-scroller.getBoundingClientRect().top
    if(diff<0||diff>scroller.clientHeight-32)scroller.scrollTop+=diff-scroller.clientHeight/3
  }
  const heading=page.querySelector('h1')
  document.title=heading.textContent+' · LuaBNM'
  set_outline(page)
  close_search()
  toggle_menu(false)
  window.scrollTo(0,0)
  if(event){
    heading.tabIndex=-1
    heading.focus({preventScroll:true})
  }
}

function fallback_index(){
  return Array.from(side.querySelectorAll('a'),link=>{
    const id=link.hash.slice(1)
    const page=by_id(id)
    return [id,link.textContent,page?.querySelector('.sig')?.textContent||'',page?.querySelector('small')?.textContent||'']
  })
}

function get_index(){
  if(!search_index){
    search_index=fetch('assets/search.json').then(response=>{
      if(!response.ok)throw Error('Search index unavailable')
      return response.json()
    }).catch(fallback_index).then(rows=>rows.map(item=>[item,item.join(' ').toLowerCase()]))
  }
  return search_index
}

async function update_search(){
  const ticket=++request
  const terms=search.value.toLowerCase().trim().split(/\s+/).filter(Boolean)
  if(!terms.length){close_search();return}
  const index=await get_index()
  if(ticket!==request)return
  const found=[]
  for(const [[id,title,signature,group],haystack] of index){
    if(!terms.every(term=>haystack.includes(term)))continue
    const link=document.createElement('a')
    link.href='#'+id
    link.textContent=(group?group+' / ':'')+title
    found.push(link)
    if(found.length===20)break
  }
  search_status.textContent=found.length?found.length+' matching topics':'No matching topics'
  if(!found.length){
    const empty=document.createElement('p')
    empty.textContent='No matching topics'
    found.push(empty)
  }
  results.replaceChildren(...found)
  results.hidden=false
}

set_theme(manual_theme?manual_theme==='dark':system_theme.matches)
system_theme.addEventListener('change',event=>{
  if(!manual_theme)set_theme(event.matches)
})
theme_button.addEventListener('click',()=>{
  const dark=!document.documentElement.classList.contains('dark')
  manual_theme=dark?'dark':'light'
  set_theme(dark)
  try{localStorage.setItem('bnm_docs_theme',manual_theme)}
  catch{}
})
menu.addEventListener('click',()=>{
  const open=!side.classList.contains('open')
  toggle_menu(open)
  if(open)side.querySelector('section:not([hidden]) summary')?.focus()
})
desktop.addEventListener('change',()=>toggle_menu(false))
window.addEventListener('hashchange',route)
search.addEventListener('input',update_search)
search.addEventListener('focus',()=>{
  if(results.hidden&&search.value.trim())update_search()
})
document.addEventListener('click',async event=>{
  const skip=event.target.closest('.skip')
  if(skip){
    event.preventDefault()
    toggle_menu(false)
    root.focus()
    root.scrollIntoView({block:'start'})
    return
  }
  const link=event.target.closest('a')
  if(!event.target.closest('.query')||link)close_search()
  if(link&&side.classList.contains('open'))toggle_menu(false,link.hash===location.hash)
  const button=event.target.closest('[data-copy]')
  if(!button)return
  const snippet=button.nextElementSibling
  try{
    await navigator.clipboard.writeText(snippet.textContent)
    button.textContent='Copied'
  }catch{
    const range=document.createRange()
    range.selectNodeContents(snippet)
    getSelection().removeAllRanges()
    getSelection().addRange(range)
    button.textContent='Selected'
  }
  setTimeout(()=>button.textContent='Copy',1500)
})
document.addEventListener('keydown',event=>{
  if(event.key==='Escape'){
    if(side.classList.contains('open'))toggle_menu(false,true)
    if(!results.hidden&&results.contains(document.activeElement))search.focus()
    close_search()
    return
  }
  if(event.key==='/'&&!event.altKey&&!event.ctrlKey&&!event.metaKey&&!event.target.closest('input,textarea,select,[contenteditable]')){
    event.preventDefault()
    search.focus()
    return
  }
  if(results.hidden)return
  const matches=[...results.querySelectorAll('a')]
  if(event.target===search&&event.key==='Enter'&&matches.length){
    event.preventDefault()
    matches[0].click()
  }
  if((event.target===search||results.contains(event.target))&&['ArrowDown','ArrowUp'].includes(event.key)&&matches.length){
    event.preventDefault()
    const current=matches.indexOf(event.target)
    const next=event.key==='ArrowDown'?current+1:current-1
    if(next<0||next>=matches.length)search.focus()
    else matches[next].focus()
  }
})
route()
