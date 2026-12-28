from pathlib import Path
import os
from playwright.sync_api import sync_playwright
root=Path(__file__).resolve().parents[1]
docs=root/'docs'
with sync_playwright() as pw:
    browser=pw.chromium.launch(executable_path=os.getenv('CHROMIUM_BIN','/usr/bin/chromium'),args=['--no-sandbox'])
    for width in [360,768,1280,1920]:
        page=browser.new_page(viewport={'width':width,'height':844})
        page.set_default_timeout(3200)
        errors=[]
        page.on('pageerror',lambda error:errors.append(str(error)))
        page.route('http://localhost/**',lambda route:route.fulfill(path=docs/route.request.url.split('localhost/')[1]))
        page.goto('http://localhost/index.html#ref/probe')
        page.wait_for_timeout(120)
        assert page.locator('#root article:visible h1').bounding_box()['y']>=104
        page.locator('#root article:visible [data-example]').click()
        page.wait_for_function("location.hash.startsWith('#ref/probe~')")
        page.reload()
        page.wait_for_timeout(140)
        y=page.locator('article:visible h2').first.bounding_box()['y']
        assert 104<=y<300,(width,y)
        page.locator('#search').fill('compare two snapshots')
        page.locator('#search_results a').first.click()
        page.locator('#theme_btn').click()
        page.locator('#search').fill('blocked scene actions')
        page.locator('#search_results a').first.click()
        page.wait_for_function("location.hash==='#workspace/ftrack'")
        failures=page.evaluate("""()=>{
          const failures=[];
          for(const article of pages){
            history.replaceState(null,'','#'+article.id);
            route();
            if(article.hidden||!article.querySelector('h1')||document.body.scrollWidth>innerWidth+2)failures.push(article.id);
            if(article.querySelector('.page_actions')&&!article.querySelector('.snippet'))failures.push(article.id+' example');
          }
          return failures;
        }""")
        assert not failures,failures
        assert not errors,errors
        print(width,page.locator('article').count(),'pages passed')
        page.close()
    browser.close()
