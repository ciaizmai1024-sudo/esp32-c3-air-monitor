#pragma once
namespace air_monitor::history {
inline constexpr char kHistoryPage[] = R"airhistory(<!doctype html>
<html lang="zh-CN">
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>空气监测 · 历史曲线</title>
<style>
:root{color-scheme:light dark;font-family:system-ui,sans-serif}
body{max-width:920px;margin:auto;padding:16px}
a{color:#067391}h1{margin:.5em 0}h2{font-size:1.05rem;margin:.5em 0}
nav{display:flex;gap:8px;flex-wrap:wrap}button{padding:7px 12px}button[aria-pressed=true]{font-weight:bold;outline:2px solid #067391}
figure{margin:16px 0;padding:12px;border:1px solid #8886;border-radius:10px}
svg{width:100%;height:auto;display:block;overflow:visible}
small{display:block;margin:.7em 0;color:inherit}
</style>
<body>
<a href="/">← 返回设备</a>
<h1>历史曲线</h1>
<nav aria-label="时间范围">
<button type="button" data-range="24h" aria-pressed="true">24 小时</button>
<button type="button" data-range="7d" aria-pressed="false">7 天</button>
<button type="button" data-range="180d" aria-pressed="false">180 天</button>
<button type="button" id="reload">刷新</button>
</nav>
<p id="status" role="status">正在读取历史数据…</p>
<small>每小时保存首次有效读数。暂停、休眠未取得数据、关机和未校时的时段不补写。180 天视图为 UTC 每日均值，存满滚动覆盖。</small>
<div id="charts"></div>
<script>
(() => {
  const status = document.getElementById("status");
  const charts = document.getElementById("charts");
  const ns = "http://www.w3.org/2000/svg";
  const defs = [["温度 (°C)",1,.1,"#dc6c26"],["湿度 (%RH)",2,.1,"#2687dc"],["PM2.5 (µg/m³)",3,1,"#29a480"]];
  const hour = 3600, day = 24 * hour;
  const fmtTime = new Intl.DateTimeFormat(undefined,{month:"numeric",day:"numeric",hour:"2-digit",minute:"2-digit"});
  const fmtDay = new Intl.DateTimeFormat(undefined,{month:"numeric",day:"numeric",timeZone:"UTC"});
  const fmt = new Intl.NumberFormat(undefined,{maximumFractionDigits:1});
  let selected = "24h", sequence = 0;

  function svg(name, attrs, text) {
    const el = document.createElementNS(ns, name);
    for (const [k,v] of Object.entries(attrs)) el.setAttribute(k,v);
    if (text !== undefined) el.textContent = text;
    return el;
  }

  function render(points, endHour, range) {
    const daily = range === "180d", step = daily ? day : hour;
    const end = daily ? Math.floor(endHour / day) * day : endHour;
    const start = end - step * ({"24h":24,"7d":168,"180d":180}[range] - 1);
    const formatTime = daily ? fmtDay : fmtTime;
    for (const [title, index, scale, color] of defs) {
      const panel = document.createElement("figure");
      const header = document.createElement("h2");
      header.textContent = title;
      panel.append(header);
      const values = points.map(p=>p[index] * scale);
      const near = values.at(-1);
      const recent = document.createElement("small");
      recent.textContent = "最后一条：" + fmt.format(near) + " · " + formatTime.format(points.at(-1)[0] * 1000);
      panel.append(recent);
      const min = Math.min(...values), max = Math.max(...values);
      const pad = max === min ? Math.max(.5, Math.abs(min)*.025) : (max-min)*.08;
      const lo = min-pad, hi = max+pad;
      const w=640, x0=55, x1=623, y0=12, y1=138;
      const x = t => x0 + (t-start)*(x1-x0)/(end-start);
      const y = n => y1 - (n-lo)*(y1-y0)/(hi-lo);
      const graph=svg("svg",{viewBox:"0 0 640 166",role:"img","aria-label":title});
      for (let i=0;i<=4;i++) {
        const hh=y0+(y1-y0)*i/4;
        graph.append(svg("path",{d:"M"+x0+" "+hh+"H"+x1,stroke:"currentColor",opacity:".18"}));
        graph.append(svg("text",{x:x0-6,y:hh+4,"text-anchor":"end",fill:"currentColor","font-size":12},fmt.format(hi-(hi-lo)*i/4)));
      }
      for (let i=0;i<=3;i++) {
        const t=Math.round((start+(end-start)*i/3)/step)*step;
        graph.append(svg("text",{x:x(t),y:159,"text-anchor":i===0?"start":i===3?"end":"middle",fill:"currentColor","font-size":12},formatTime.format(t*1000)));
      }
      let d="", prev=null;
      for (const [i,p] of points.entries()) {
        d+=(prev!==null && p[0]-prev<=step ? "L" : "M")+x(p[0]).toFixed(2)+" "+y(values[i]).toFixed(2);
        prev=p[0];
      }
      graph.append(svg("path",{d,fill:"none",stroke:color,"stroke-width":2}));
      for (const [i,p] of points.entries()) {
        const c=svg("circle",{cx:x(p[0]),cy:y(values[i]),r:2.7,fill:color});
        c.append(svg("title",{},formatTime.format(p[0]*1000)+" · "+fmt.format(values[i])));
        graph.append(c);
      }
      panel.append(graph);
      charts.append(panel);
    }
  }

  async function load(range) {
    const request = ++sequence;
    selected=range;
    charts.replaceChildren();
    status.textContent="正在读取历史数据…";
    for (const b of document.querySelectorAll("[data-range]"))
      b.setAttribute("aria-pressed",String(b.dataset.range===range));
    try {
      const r=await fetch("/history/"+range,{cache:"no-store"});
      const data=await r.json();
      if (request!==sequence) return;
      if (!r.ok) {
        status.textContent=data.error==="clock"?"设备还没有完成校时。请联网校时后再试。":"设备暂时无法读取历史数据。";
        return;
      }
      if (!data.points.length) {
        status.textContent="此范围内还没有记录。校时后等传感器取得一次有效采样。";
        return;
      }
      status.textContent=range==="180d"?"共 "+data.points.length+" 天有记录":"共 "+data.points.length+" 小时有记录";
      render(data.points,data.end,range);
    } catch (_) {
      if (request===sequence) status.textContent="连接中断，请稍后刷新。";
    }
  }
  for (const b of document.querySelectorAll("[data-range]")) b.onclick=()=>load(b.dataset.range);
  document.getElementById("reload").onclick=()=>load(selected);
  load(selected);
})();
</script>
</body></html>
)airhistory";
}  // namespace air_monitor::history
