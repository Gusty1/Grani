#pragma once

// APP 完成前的簡易遙控頁：手機連 Grani 熱點 → 瀏覽器開 192.168.4.1
// 走跟 APP 一樣的 WebSocket 協定（docs/websocket-protocol.md），按住方向鍵才會動，放開就停
const char CONTROL_PAGE[] PROGMEM = R"html(<!doctype html>
<meta charset="utf-8"><meta name="viewport" content="width=device-width,user-scalable=no">
<title>Grani</title>
<style>
body{font-family:sans-serif;margin:12px;user-select:none;-webkit-user-select:none}
button{width:31%;padding:16px 0;margin:1%;font-size:17px;touch-action:none;-webkit-touch-callout:none}
#stop{background:#c62828;color:#fff}
</style>
<h3 id="st">連線中…</h3>
<div>
<button disabled></button><button data-m="1,0">前進</button><button disabled></button>
<button data-m="0,-1">左轉</button><button id="stop">停車</button><button data-m="0,1">右轉</button>
<button disabled></button><button data-m="-1,0">後退</button><button disabled></button>
</div>
<h4>檔位</h4>
<button onclick="send({cmd:'gear',value:1})">1</button><button onclick="send({cmd:'gear',value:2})">2</button><button onclick="send({cmd:'gear',value:3})">3</button>
<h4>燈條</h4>
<button onclick="glow({r:255,g:0,b:0,rainbow:false})">紅</button><button onclick="glow({r:0,g:255,b:0,rainbow:false})">綠</button><button onclick="glow({r:0,g:0,b:255,rainbow:false})">藍</button>
<button onclick="glow({r:255,g:255,b:255,rainbow:false})">白</button><button onclick="glow({r:160,g:0,b:255,rainbow:false})">紫</button><button onclick="glow({rainbow:true})">彩色</button>
<button onclick="glow({effect:'solid'})">恆亮</button><button onclick="glow({effect:'breathe'})">呼吸</button><button onclick="glow({effect:'blink'})">閃爍</button>
<button onclick="glow({effect:'chase'})">跑馬燈</button><button onclick="glow({effect:'flow'})">流動</button><button onclick="glow({r:0,g:0,b:0,rainbow:false})">關</button>
<script>
const st=document.getElementById('st');
let ws,vy=0,w=0,tick=0;
const g={r:255,g:0,b:0,brightness:128,effect:'solid',speed:5,rainbow:false};
function send(o){if(ws&&ws.readyState===1)ws.send(JSON.stringify(o))}
function glow(p){Object.assign(g,p);send(Object.assign({cmd:'underglow'},g))}
function show(m){const a={none:'',low:'・低電量',cutoff:'・電量過低，馬達已停止'}[m.alert];st.textContent=`電量 ${m.battery}%（${m.voltage}V）・${m.gear} 檔${a}`}
function connect(){
  ws=new WebSocket('ws://'+location.hostname+':81');
  ws.onmessage=e=>{const m=JSON.parse(e.data);if(m.cmd==='status')show(m)};
  ws.onclose=()=>{st.textContent='斷線，2 秒後重連…';setTimeout(connect,2000)};
}
function drive(a,b){vy=a;w=b;send({cmd:'move',vy,w})}
document.querySelectorAll('[data-m]').forEach(b=>{
  const [a,c]=b.dataset.m.split(',').map(Number);
  b.onpointerdown=e=>{b.setPointerCapture(e.pointerId);drive(a,c)};
  b.onpointerup=b.onpointercancel=()=>drive(0,0);
  b.oncontextmenu=e=>e.preventDefault();
});
document.getElementById('stop').onclick=()=>{vy=0;w=0;send({cmd:'stop'})};
setInterval(()=>{tick++;if(vy||w)send({cmd:'move',vy,w});else if(tick%5===0)send({cmd:'ping'})},100);
connect();
</script>)html";
