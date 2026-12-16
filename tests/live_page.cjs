const assert=require('node:assert/strict');
const {readFileSync}=require('node:fs');
const {test}=require('node:test');
const vm=require('node:vm');
const file=process.argv[2]||'live_cards.inc';
const raw=readFileSync(file,'utf8');
const code=Array.from(raw.matchAll(/<script>([\s\S]*?)<\/script>/g)).find(m=>m[1].includes("fetch('/air-live'"))[1];
test('live dashboard handles startup, readings, lost connection, recovery',async ()=>{
 const elements={};
 const tasks=[];
 const results=[
  {pm25:23,temp:18.3,rh:0,pm1:null,pm10:30,hcho:null,phase:5},
  null,
  {pm25:51,temp:19.1,rh:45,pm1:20,pm10:60,hcho:11,phase:3},
  {pm25:null,temp:null,rh:null,pm1:null,pm10:null,hcho:null,phase:0}
 ];
 vm.runInNewContext(code,{
  AbortController,
  document:{querySelector:k=>elements[k]??(elements[k]={})},
  fetch:async(path,opts)=>{assert.equal(path,'/air-live');assert.equal(opts.cache,'no-store');const r=results.shift();return {ok:!!r,json:async()=>r};},
  setTimeout:(cb,delay)=>{if(delay===5000)tasks.push(cb);return 1;},
  clearTimeout:()=>{}
 });
 const settle=()=>new Promise(r=>setImmediate(r));
 await settle();
 assert.equal(elements['#read-pm25'].textContent,'23');
 assert.equal(elements['#read-rh'].textContent,'0.0');
 assert.equal(elements['#read-hcho'].textContent,'—');
 assert.match(elements['#air-live-state'].textContent,/休眠/);
 await tasks.shift()();
 assert.match(elements['#air-live-state'].textContent,/连接暂时中断/);
 assert.equal(elements['#read-pm25'].textContent,'23');
 await tasks.shift()();
 assert.equal(elements['#read-pm25'].textContent,'51');
 await tasks.shift()();
 assert.equal(elements['#read-pm25'].textContent,'—');
 assert.match(elements['#air-live-state'].textContent,/尚无有效读数/);
});
