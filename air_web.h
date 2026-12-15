#pragma once

#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

#include <bootloader_random.h>
#include <esp_random.h>

#include "esphome/core/preferences.h"
#include "esphome/components/web_server/web_server.h"
#include "esphome/components/web_server_base/web_server_base.h"

namespace esphome::web_server {

inline constexpr char DASHBOARD[] = R"HTML(<!doctype html><html lang="zh-CN"><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>空气监测器</title>
<style>body{margin:0;font:16px system-ui;background:#f5faf9;color:#123633}nav{padding:12px;display:flex;gap:14px;align-items:center;flex-wrap:wrap}a{color:#065950}iframe{border:0;width:100%;height:calc(100dvh - 64px);min-height:430px}small{color:#406865}</style>
<nav><strong>空气监测器</strong><a href="/history">历史曲线</a><a href="/ota">网页 OTA</a><small id="state"></small></nav>
<iframe src="/live" title="实时监测和设备设置"></iframe>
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
    for (size_t i = 0; i < saved.key.size(); ++i)
      std::snprintf(password_ + 2 * i, 3, "%02X", static_cast<unsigned>(saved.key[i]));
    base->set_auth_password(password_);
    base->add_handler(this);
  }

  const char *password() const { return password_; }

  bool canHandle(AsyncWebServerRequest *request) const override {
    char path[AsyncWebServerRequest::URL_BUF_SIZE];
    const auto url = request->url_to(path);
    if (request->method() == HTTP_GET)
      return url == "/" || url == "/live" || url == "/ota" || url == "/air-ready";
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
    if (request->method() == HTTP_POST) {
      request->send(403, "text/plain", "Use the device's own OTA page");
      return;
    }
    char path[AsyncWebServerRequest::URL_BUF_SIZE];
    const auto url = request->url_to(path);
    if (url == "/live") {
      live_->handle_index_request(request);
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
    const bool dashboard = url == "/";
    auto *response = request->beginResponse(200, "text/html; charset=utf-8",
        reinterpret_cast<const uint8_t *>(dashboard ? DASHBOARD : OTA_PAGE),
        dashboard ? sizeof(DASHBOARD) - 1 : sizeof(OTA_PAGE) - 1);
    response->addHeader("Cache-Control", "no-store");
    response->addHeader("X-Frame-Options", "SAMEORIGIN");
    response->addHeader("Content-Security-Policy",
                        "default-src 'self'; script-src 'self' 'unsafe-inline'; style-src 'self' 'unsafe-inline'; "
                        "connect-src 'self'; frame-ancestors 'self'; form-action 'self'; base-uri 'none'");
    request->send(response);
  }

 private:
  static constexpr uint32_t PASSWORD_MAGIC = 0x304C5741U;
  struct PasswordRecord {
    uint32_t magic;
    std::array<uint8_t, 8> key;
  };
  char password_[17]{};
  uint32_t boot_id_{};
  WebServer *live_{};
};

inline AirPages &air_pages() {
  static AirPages pages;
  return pages;
}

}  // namespace esphome::web_server
