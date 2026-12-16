const assert=require('node:assert/strict'),fs=require('node:fs'),path=require('node:path'),vm=require('node:vm'),{test}=require('node:test');
const code=fs.readFileSync(path.join(__dirname,'..','settings_page.h'),'utf8').match(/<script>([\s\S]*?)<\/script>/)[1];
const initial={minutes:7,seconds:15,monitor:true,continuous:false,oled_chinese:false,automatic_updates:true};
async function page(poll,postStatus=202){
 const ids=['controls','status','defaults','settings','minutes','seconds','monitor','continuous','oled_chinese','automatic_updates'];
 const dom=Object.fromEntries(ids.map(k=>[k,{}]));dom.controls.disabled=true;
 const calls=[];let reads=0;
 const fetch=async (url,opts)=>{assert.equal(url,'/air-settings');calls.push(opts);if(opts.method==='POST')return {status:postStatus,ok:postStatus===202};return {ok:true,json:async()=>reads++===0?initial:poll(reads)};};
 vm.runInNewContext(code,{document:{getElementById:id=>dom[id]},fetch,AbortSignal,setTimeout:cb=>queueMicrotask(cb)});
 await new Promise(r=>setImmediate(r));
 return {dom,calls,submit:()=>dom.settings.onsubmit({preventDefault(){}})};
}
test('loads saved settings and confirms new defaults only after readback',async()=>{
 const ui=await page(n=>n<4?initial:{...initial,minutes:5,seconds:40});
 assert.equal(ui.dom.minutes.value,7);ui.dom.defaults.onclick();assert.equal(ui.calls.length,1);
 await ui.submit();assert.equal(ui.calls[1].headers['X-Air-Minutes'],'5');assert.equal(ui.calls[1].headers['X-Air-Seconds'],'40');assert.equal(ui.calls[1].headers['X-Air-Monitor'],'1');assert.ok(ui.calls.length>=4);assert.equal(ui.dom.status.textContent,'设置已生效。');
});
test('invalid settings and refused or stale save never report success',async()=>{
 const ui=await page(()=>initial);ui.dom.minutes.value='1';await ui.submit();assert.equal(ui.calls.length,1);
 ui.dom.defaults.onclick();await ui.submit();assert.match(ui.dom.status.textContent,/未能确认/);assert.equal(ui.dom.controls.disabled,false);
 const blocked=await page(()=>initial,403);await blocked.submit();assert.match(blocked.dom.status.textContent,/保存未确认/);assert.equal(blocked.calls.length,2);
});
