const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');
const page = fs.readFileSync(path.join(__dirname, '..', 'history_page.h'), 'utf8');
const js = page.match(/<script>([\s\S]+)<\/script>/)[1];
class Element {
  constructor() { this.children = []; this.attributes = {}; this.dataset = {}; }
  setAttribute(k, v) { this.attributes[k] = v; }
  append(...children) { this.children.push(...children); }
  replaceChildren(...children) { this.children = children; }
}
const tick = () => new Promise(resolve => setImmediate(resolve));
(async () => {
  const nodes = {status: new Element(), charts: new Element(), reload: new Element()};
  const buttons = ['24h', '7d', '180d'].map(range => Object.assign(new Element(), {dataset:{range}}));
  const replies = [];
  const T = 1767225600;
  vm.runInNewContext(js, {
    document: {
      getElementById: id => nodes[id],
      querySelectorAll: () => buttons,
      createElement: () => new Element(),
      createElementNS: () => new Element(),
    },
    fetch: url => new Promise(resolve => replies.push({url, resolve})),
  });
  assert.equal(replies[0].url, '/history/24h');
  replies[0].resolve({ok:true,json:async()=>({end:T+3*3600,points:[[T,200,356,12],[T+3*3600,198,370,13]]})});
  await tick();
  assert.equal(nodes.charts.children.length, 3);
  assert.match(nodes.charts.children[0].children[1].textContent, /19[.,]8/);
  const line = nodes.charts.children[0].children[2].children.find(x=>x.attributes['stroke-width']);
  assert.equal(line.attributes.d.split('M').length-1, 2);  // Don't connect a gap across three hours.
  buttons[1].onclick();
  buttons[2].onclick();
  assert.equal(replies[2].url,'/history/180d');
  replies[2].resolve({ok:false,json:async()=>({error:'clock'})});
  await tick();
  assert.match(nodes.status.textContent,/还没有完成校时/);
  replies[1].resolve({ok:true,json:async()=>({end:T,points:[[T,190,350,30]]})});
  await tick();
  assert.equal(nodes.charts.children.length,0);  // stale range response must not win.
  assert.match(nodes.status.textContent,/还没有完成校时/);
})().catch(err=>{console.error(err);process.exitCode=1;});
