#pragma once
namespace esphome::web_server {
inline constexpr char SETTINGS_PAGE[] = R"HTML(<!doctype html><html lang="zh-CN"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>设备设置</title>
<style>body{font:16px system-ui;background:#f5faf9;color:#123633;max-width:620px;margin:28px auto;padding:16px}nav{display:flex;gap:14px;flex-wrap:wrap}a{color:#065950}fieldset{border:1px solid #a6c5c1;border-radius:8px;margin:16px 0}label{display:block;margin:12px 0}input[type=number]{width:6em}input,button{font:inherit;padding:5px}small{color:#406865}</style>
<nav><a href="/">实时读数</a><a href="/history">历史曲线</a><a href="/access">密码设置</a><a href="/ota">网页 OTA</a></nav><h1>设备设置</h1>
<form id="settings"><fieldset id="controls" disabled><legend>采样与设备</legend>
<label><input type="checkbox" id="monitor"> 启用监测</label>
<label><input type="checkbox" id="continuous"> 连续采样（不休眠）</label>
<label>采样间隔 <input type="number" id="minutes" min="2" max="60" step="1" required> 分钟</label>
<label>采样时长 <input type="number" id="seconds" min="5" max="60" step="1" required> 秒</label>
<small>默认每 5 分钟开始一轮：先预热 30 秒，再采样 40 秒。连续采样不使用这两项时间；关闭监测会停止采样。</small>
<label><input type="checkbox" id="oled_chinese"> OLED 使用中文</label>
<label><input type="checkbox" id="automatic_updates"> 自动安装 GitHub 正式版更新</label>
<button id="defaults" type="button">填入默认采样值</button> <button type="submit">保存设置</button>
</fieldset></form><p role="status" id="status">正在读取当前设置…</p>
<script>
const el=id=>document.getElementById(id),controls=el('controls'),status=el('status');
const flags={monitor:'X-Air-Monitor',continuous:'X-Air-Continuous',oled_chinese:'X-Air-OLED-Chinese',automatic_updates:'X-Air-Automatic-Updates'};
const limits={minutes:[2,60],seconds:[5,60]};
const valid=v=>v&&Object.keys(limits).every(k=>Number.isInteger(v[k])&&v[k]>=limits[k][0]&&v[k]<=limits[k][1])&&Object.keys(flags).every(k=>typeof v[k]==='boolean');
const failed=r=>Error(r.status===401?'请重新打开网页并登录。':r.status===403?'请从设备自己的设置页操作。':r.status===409?'设备正处理另一项设置，请稍后再试。':'设备返回 HTTP '+r.status+'。');
const query=options=>fetch('/air-settings',{cache:'no-store',signal:AbortSignal.timeout(2500),...options});
const error=e=>e instanceof TypeError||e.name==='TimeoutError'?'请检查网络后刷新。':e.message;
async function readSettings(){const r=await query();if(!r.ok)throw failed(r);const v=await r.json();if(!valid(v))throw Error('读到的设置格式不正确，请刷新重试。');return v}
function show(v){for(const k of Object.keys(limits))el(k).value=v[k];for(const k of Object.keys(flags))el(k).checked=v[k]}
el('defaults').onclick=()=>{el('minutes').value='5';el('seconds').value='40';status.textContent='已填入默认值，点击「保存设置」后才生效。'};
(async()=>{try{show(await readSettings());controls.disabled=false;status.textContent=''}catch(e){status.textContent='读取设置失败。'+error(e)}})();
el('settings').onsubmit=async e=>{e.preventDefault();if(controls.disabled)return;
 const target={minutes:el('minutes').value===''?null:Number(el('minutes').value),seconds:el('seconds').value===''?null:Number(el('seconds').value)};
 const headers={'X-Air-Minutes':String(target.minutes),'X-Air-Seconds':String(target.seconds)};
 for(const [key,header] of Object.entries(flags)){target[key]=el(key).checked;headers[header]=target[key]?'1':'0';}
 if(!valid(target)){status.textContent='间隔需为 2–60 分钟，采样时长需为 5–60 秒，请输入整数。';return}
 controls.disabled=true;status.textContent='正在保存并确认…';
 try{const r=await query({method:'POST',headers});if(r.status!==202)throw failed(r);
  for(let i=0;i<8;i++){await new Promise(resolve=>setTimeout(resolve,300));let actual;try{actual=await readSettings()}catch(e){continue}
   if(Object.keys(target).every(key=>actual[key]===target[key])){show(actual);status.textContent='设置已生效。';return}}
  status.textContent='请求已接收，但未能确认生效。请刷新查看设备当前设置。';
 }catch(e){status.textContent='保存未确认。'+error(e)}finally{controls.disabled=false}
};
</script></html>)HTML";
}
