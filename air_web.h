#pragma once

#include "air_live.h"
#include "settings_bridge.h"
#include "settings_page.h"

#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

#include <bootloader_random.h>
#include <esp_random.h>

#include "web_access.h"
#include "esphome/core/preferences.h"
#include "esphome/components/web_server/web_server.h"
#include "esphome/components/web_server_base/web_server_base.h"

namespace esphome::web_server {

inline constexpr char DASHBOARD[] = R"HTML(<!doctype html><html lang="zh-CN"><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>空气监测器</title>
<style>body{margin:0;font:16px system-ui;background:#f5faf9;color:#123633}nav{padding:12px;display:flex;gap:14px;align-items:center;flex-wrap:wrap}a{color:#065950}iframe{border:0;width:100%;height:calc(100dvh - 64px);min-height:430px}small{color:#406865}</style>
<nav><strong>空气监测器</strong><a href="/live">设备设置</a><a href="/history">历史曲线</a><a href="/ota">网页 OTA</a><a href="/access">密码设置</a><small id="state"></small></nav>
<section id="air-cards" aria-label="实时读数">
<style>
#air-cards{max-width:960px;margin:auto;padding:0 16px 24px}
#air-cards h1{font-size:1.25em;margin:.75em 0 .35em}
#air-cards p{min-height:1.4em;margin:.35em 0 .9em}
#air-cards dl{display:grid;grid-template-columns:repeat(auto-fit,minmax(140px,1fr));gap:12px;margin:0}
#air-cards dl div{background:#fff;border:1px solid #d8e8e3;border-radius:10px;padding:12px}
#air-cards dd{margin:.4em 0 0;font-size:1.35em;font-weight:650;font-variant-numeric:tabular-nums}
#air-cards dd small{font-size:.65em;font-weight:400}
</style>
<h1>空气检测器 · 实时读数</h1>
<p id="air-live-state" role="status">正在读取…</p>
<dl>
<div><dt>PM2.5</dt><dd><span id="read-pm25">—</span> <small>µg/m³</small></dd></div>
<div><dt>温度</dt><dd><span id="read-temp">—</span> <small>°C</small></dd></div>
<div><dt>相对湿度</dt><dd><span id="read-rh">—</span> <small>%</small></dd></div>
<div><dt>PM1.0</dt><dd><span id="read-pm1">—</span> <small>µg/m³</small></dd></div>
<div><dt>PM10</dt><dd><span id="read-pm10">—</span> <small>µg/m³</small></dd></div>
<div><dt>甲醛</dt><dd><span id="read-hcho">—</span> <small>µg/m³</small></dd></div>
</dl>
</section>
<script>
(()=>{
 const fields={pm25:0,temp:1,rh:1,pm1:0,pm10:0,hcho:0};
 const phases=['等待传感器','监测已暂停，保留上次读数','传感器预热中，保留上次读数','正在采样','持续采样中','传感器休眠，保留上次读数'];
 const status=document.querySelector('#air-live-state');
 let seen=false;
 async function pull(){
  const controller=new AbortController();
  const timeout=setTimeout(()=>controller.abort(),3000);
  try{
   const r=await fetch('/air-live',{cache:'no-store',signal:controller.signal});
   if(!r.ok) throw Error();
   const values=await r.json();
   const any=Object.keys(fields).some(k=>Number.isFinite(values[k]));
   Object.entries(fields).forEach(([k,digits])=>{
    document.querySelector('#read-'+k).textContent=Number.isFinite(values[k])?values[k].toFixed(digits):'—';
   });
   seen=any;
   status.textContent=any?(phases[values.phase]||'已连接'):(phases[values.phase]||'已连接')+' · 尚无有效读数';
  }catch(e){
   status.textContent=seen?'连接暂时中断，显示上次读数…':'暂时无法读取设备，正在重试…';
  }finally{
   clearTimeout(timeout);
   setTimeout(pull,5000);
  }
 }
 pull();
})()
</script>
<script>
let boot="";
async function tick(){
 try{
  const r=await fetch('/air-ready',{cache:'no-store',signal:AbortSignal.timeout(3000)});
  if(!r.ok)throw Error();
  const v=await r.text();
  if(boot&&v!==boot){location.reload();return}
  boot=v;document.querySelector('#state').textContent='';
 }catch(e){document.querySelector('#state').textContent='设备暂时离线，等它重新连接…'}
 setTimeout(tick,5000)
}
tick()
</script></html>)HTML";

inline constexpr char OTA_PAGE[] = R"HTML(<!doctype html><html lang="zh-CN"><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>网页 OTA</title>
<style>body{font:16px system-ui;background:#f5faf9;color:#123633;max-width:620px;margin:40px auto;padding:16px}input,button,progress{max-width:100%;margin:10px 0}a{color:#065950}</style>
<a href="/">返回实时监测</a><h1>网页 OTA</h1><p>只选择适用于本机的 ESP32‑C3 <code>.ota.bin</code>。不要选出厂整包，升级时不要断电。</p>
<form id="ota"><input type="file" id="file" accept=".bin" required><br><button>上传并升级</button></form>
<progress hidden max="100" value="0"></progress><p role="status"></p>
<script>
const form=document.querySelector('form'),pick=document.querySelector('input'),bar=document.querySelector('progress'),status=document.querySelector('[role=status]'),button=document.querySelector('button');
async function readBoot(){
 const r=await fetch('/air-ready',{cache:'no-store',signal:AbortSignal.timeout(3000)});
 if(!r.ok)throw Error();return r.text()
}
form.addEventListener('submit',async event=>{
 event.preventDefault();
 const fw=pick.files[0];if(!fw||!fw.name.endsWith('.ota.bin')||fw.size===0||fw.size>0x1c0000){status.textContent='请选择大小正确的 .ota.bin 固件。';return}
 if(!confirm('开始升级？成功后设备会重启一次。'))return;
 let old;button.disabled=true;
 try{old=await readBoot()}catch(e){status.textContent='没连接到设备，未上传。';button.disabled=false;return}
 const xhr=new XMLHttpRequest(), data=new FormData();
 data.append('update',fw);
 bar.hidden=false;bar.value=0;status.textContent='正在上传，别断电…';
 xhr.upload.onprogress=e=>{if(e.lengthComputable)bar.value=e.loaded/e.total*100}
 const wait=async()=>{
  status.textContent='等待设备重启并重新连接…';
  const cutoff=Date.now()+90000;
  while(Date.now()<cutoff){
   await new Promise(r=>setTimeout(r,1800));
   try{if(await readBoot()!==old){location.replace('/');return}}catch(e){}
  }
  status.textContent='未确认设备已重启。请检查设备后再操作，不要直接重复上传。'
 }
 xhr.onload=()=>{
  if(xhr.status===200&&xhr.responseText.trim()==='Update Successful!'){void wait();return}
  status.textContent=xhr.status===200?'设备未接受固件，请核对版本和型号。':'设备拒绝更新（HTTP '+xhr.status+'）。';
  button.disabled=false
 }
 xhr.onerror=xhr.ontimeout=()=>{void wait()}
 xhr.open('POST','/update');xhr.timeout=90000;xhr.send(data)
})
</script></html>)HTML";

inline constexpr char ACCESS_PAGE[] = R"HTML(<!doctype html><html lang="zh-CN"><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>密码设置</title>
<style>body{font:16px system-ui;background:#f5faf9;color:#123633;max-width:620px;margin:40px auto;padding:16px}label{display:block;margin:14px 0}</style>
<a href="/">返回首页</a><h1>密码设置</h1>
<p>用户名固定为 <code>air</code>。此页面和网页升级始终需要密码。请只在可信局域网内修改。</p>
<form id="access">
 <label>新密码（不改就留空） <input id="pw" type="password" minlength="8" maxlength="16" pattern="[A-Za-z0-9_\-]{8,16}" autocomplete="new-password"></label>
 <label>确认新密码 <input id="again" type="password" maxlength="16" autocomplete="new-password"></label>
 <label><input id="public" type="checkbox"> 免密查看实时读数和历史</label>
 <button disabled>保存</button>
</form><p role="status"></p>
<script>
const form=document.querySelector('form'),pw=document.querySelector('#pw'),again=document.querySelector('#again'),pub=document.querySelector('#public'),status=document.querySelector('[role=status]'),button=document.querySelector('button');
(async()=>{
 try { const r=await fetch('/air-access',{cache:'no-store'}); if(!r.ok)throw Error(); pub.checked=(await r.json()).public_read; button.disabled=false; }
 catch(e){status.textContent='读不到设置，请重新打开网页并登录。'}
})();
form.onsubmit=async(e)=>{
 e.preventDefault();
 if(pw.value!==again.value){status.textContent='两次密码不一致。';return}
 if(pw.value&&!/^[A-Za-z0-9_-]{8,16}$/.test(pw.value)){status.textContent='请用 8–16 位字母、数字、短横线或下划线。';return}
 if(pub.checked&&!confirm('同一局域网内的人将能免密查看读数和历史。继续吗？'))return;
 button.disabled=true;
 const changed=Boolean(pw.value);
 try{
  const headers={'X-Air-Public-Read':pub.checked?'1':'0'};
  if(changed) headers['X-Air-New-Password']=pw.value;
  const r=await fetch('/air-access',{method:'POST',headers,cache:'no-store'});
  if(!r.ok){status.textContent='保存失败（HTTP '+r.status+'）。';button.disabled=false;return}
  pw.value=again.value='';
  status.textContent=changed?'新密码已保存。请用新密码重新登录（必要时用无痕窗口）。':'已保存。';
  if(!changed)button.disabled=false
 }catch(e){status.textContent='连接中断，请重新打开页面确认是否已保存。';button.disabled=false}
};
</script></html>)HTML";

class AirPages final : public AsyncWebHandler {
 public:
  void begin(web_server_base::WebServerBase *base, WebServer *live) {
    live_ = live;
    auto pref = global_preferences->make_preference<PasswordRecord>(0x41495032U);
    PasswordRecord saved{};
    bootloader_random_enable();
    esp_fill_random(&boot_id_, sizeof(boot_id_));
    if (!pref.load(&saved) || saved.magic != PASSWORD_MAGIC) {
      saved.magic = PASSWORD_MAGIC;
      esp_fill_random(saved.key.data(), saved.key.size());
      pref.save(&saved);
      global_preferences->sync();
    }
    bootloader_random_disable();
    air_monitor::access::Password legacy{};
    for (size_t i = 0; i < saved.key.size(); ++i)
      std::snprintf(legacy.data() + 2 * i, 3, "%02X", static_cast<unsigned>(saved.key[i]));
    air_monitor::access::settings().begin(legacy, base);
    // All handled routes enforce authorization below. Native settings and firmware
    // upload continue to use the normal authenticated ESPHome handler.
    base->add_handler_without_auth(this);
  }

  air_monitor::access::Password password() const { return air_monitor::access::settings().password(); }

  bool canHandle(AsyncWebServerRequest *request) const override {
    char path[AsyncWebServerRequest::URL_BUF_SIZE];
    const auto url = request->url_to(path);
    if (request->method() == HTTP_GET)
      return url == "/" || url == "/live" || url == "/ota" || url == "/air-ready" ||
             url == "/access" || url == "/air-access" || url == "/air-live" || url == "/air-settings";
    if (request->method() == HTTP_POST && (url == "/air-access" || url == "/air-settings")) return true;
    if (request->method() != HTTP_POST || url != "/update")
      return false;
    // The normal ESPHome OTA handler allows CLI clients without browser headers.
    // A browser upload must originate from this device page.
    const auto site = request->get_header("Sec-Fetch-Site");
    const auto origin = request->get_header("Origin");
    const auto host = request->get_header("Host");
    return (site && *site != "same-origin") ||
           (origin && (!host || *origin != "http://" + *host));
  }

  bool isRequestHandlerTrivial() const override { return false; }

  void handleRequest(AsyncWebServerRequest *request) override {
    char path[AsyncWebServerRequest::URL_BUF_SIZE];
    const auto url = request->url_to(path);
    // ESPHome v2 derives its event/REST base from window.location.pathname.
    // Keep the native UI on pathname "/" so it requests "/events", not "/live/events".
    const bool native_ui = url == "/" && request->hasParam("settings");
    const bool read_only = request->method() == HTTP_GET &&
                          ((url == "/" && !native_ui) || url == "/air-ready" || url == "/air-live");
    auto &settings = air_monitor::access::settings();
    if (!settings.authorize(request, read_only)) return;
    if (url == "/air-settings") {
      serve_device_settings(request);
      return;
    }
    if (request->method() == HTTP_POST) {
      if (url != "/air-access" || !air_monitor::access::own_browser_origin(request)) {
        request->send(403, "text/plain", "Use this device's own settings page");
        return;
      }
      const auto mode = request->get_header("X-Air-Public-Read");
      const auto password = request->get_header("X-Air-New-Password");
      if (!mode || (*mode != "0" && *mode != "1") ||
          (password && !air_monitor::access::valid_password(*password))) {
        request->send(400, "text/plain", "Invalid settings");
        return;
      }
      if (!settings.update(password ? password->c_str() : nullptr, *mode == "1")) {
        request->send(503, "text/plain", "Could not save settings");
        return;
      }
      request->send(200, "text/plain", "Saved");
      return;
    }
    if (url == "/air-access") {
      auto *response = request->beginResponse(200, "application/json",
         settings.public_read() ? R"({"public_read":true})" : R"({"public_read":false})");
      response->addHeader("Cache-Control", "no-store");
      request->send(response);
      return;
    }
    if (native_ui) {
      live_->handle_index_request(request);
      return;
    }
    if (url == "/air-live") {
      auto *response = request->beginResponse(200, "application/json", air_monitor::live::snapshot().json());
      response->addHeader("Cache-Control", "no-store");
      request->send(response);
      return;
    }
    if (url == "/air-ready") {
      char id[16];
      std::snprintf(id, sizeof(id), "%08lX", static_cast<unsigned long>(boot_id_));
      auto *response = request->beginResponse(200, "text/plain", id);
      response->addHeader("Cache-Control", "no-store");
      request->send(response);
      return;
    }
    const char *page = url == "/" ? DASHBOARD : (url == "/access" ? ACCESS_PAGE : (url == "/live" ? SETTINGS_PAGE : OTA_PAGE));
    auto *response = request->beginResponse(200, "text/html; charset=utf-8",
        reinterpret_cast<const uint8_t *>(page), std::strlen(page));
    response->addHeader("Cache-Control", "no-store");
    response->addHeader("X-Frame-Options", "SAMEORIGIN");
    response->addHeader("Content-Security-Policy",
                        "default-src 'self'; script-src 'self' 'unsafe-inline'; style-src 'self' 'unsafe-inline'; "
                        "connect-src 'self'; frame-ancestors 'self'; form-action 'self'; base-uri 'none'");
    request->send(response);
  }

 private:
  static void serve_device_settings(AsyncWebServerRequest *request) {
    using namespace air_monitor::device_settings;
    if (request->method() == HTTP_GET) {
      const auto current = bridge().current();
      if (!current) {
        request->send(503, "text/plain", "Settings not ready");
        return;
      }
      auto *response = request->beginResponse(200, "application/json", air_monitor::device_settings::json(*current));
      response->addHeader("Cache-Control", "no-store");
      request->send(response);
      return;
    }
    if (!air_monitor::access::own_browser_origin(request)) {
      request->send(403, "text/plain", "Use this device's own settings page");
      return;
    }
    const auto header = [&](const char *name) { return request->get_header(name).value_or(""); };
    Values next;
    if (!parse_uint(header("X-Air-Minutes"), 2, 60, next.minutes) ||
        !parse_uint(header("X-Air-Seconds"), 5, 60, next.seconds) ||
        !parse_flag(header("X-Air-Monitor"), next.monitor) ||
        !parse_flag(header("X-Air-Continuous"), next.continuous) ||
        !parse_flag(header("X-Air-OLED-Chinese"), next.oled_chinese) ||
        !parse_flag(header("X-Air-Automatic-Updates"), next.automatic_updates)) {
      request->send(400, "text/plain", "Invalid settings");
      return;
    }
    if (!bridge().submit(next)) {
      request->send(409, "text/plain", "Settings busy");
      return;
    }
    request->send(202, "text/plain", "Accepted");
  }

  static constexpr uint32_t PASSWORD_MAGIC = 0x304C5741U;
  struct PasswordRecord {
    uint32_t magic;
    std::array<uint8_t, 8> key;
  };
  uint32_t boot_id_{};
  WebServer *live_{};
};

inline AirPages &air_pages() {
  static AirPages pages;
  return pages;
}

}  // namespace esphome::web_server
