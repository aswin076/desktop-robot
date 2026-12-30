#ifndef WEB_DASHBOARD_PAGE_H
#define WEB_DASHBOARD_PAGE_H

#include <Arduino.h>

// The whole dashboard: one self-contained page, no external CSS, fonts, or
// scripts. The robot has no internet access and must not need any, so anything
// fetched from a CDN would simply fail to load.
//
// Lives in flash (PROGMEM), so it costs no RAM until it is streamed out.
static const char DASHBOARD_HTML[] PROGMEM = R"HTML(<!doctype html>
<html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Desktop Robot</title>
<style>
:root{--bg:#0e1116;--card:#171c24;--line:#252c37;--fg:#e6edf3;--mut:#8b98a8;
--acc:#00e1ff;--ok:#3fb950;--bad:#f85149;--warn:#d29922}
*{box-sizing:border-box}
body{margin:0;background:var(--bg);color:var(--fg);
font:14px/1.5 ui-sans-serif,system-ui,-apple-system,Segoe UI,Roboto,sans-serif}
.wrap{max-width:860px;margin:0 auto;padding:16px}
header{display:flex;align-items:baseline;gap:10px;flex-wrap:wrap;margin-bottom:4px}
h1{font-size:19px;margin:0;letter-spacing:.3px}
.id{color:var(--acc);font-family:ui-monospace,Menlo,Consolas,monospace;font-size:13px}
.dot{display:inline-block;width:8px;height:8px;border-radius:50%;margin-right:6px}
.live{background:var(--ok)}.dead{background:var(--bad)}
.sub{color:var(--mut);font-size:12px;margin-bottom:14px}
.grid{display:grid;gap:12px;grid-template-columns:repeat(auto-fit,minmax(250px,1fr))}
.card{background:var(--card);border:1px solid var(--line);border-radius:10px;padding:12px 14px}
.card h2{font-size:11px;text-transform:uppercase;letter-spacing:.9px;
color:var(--mut);margin:0 0 10px;font-weight:600}
.big{font-size:17px;font-weight:600;color:var(--acc);
font-family:ui-monospace,Menlo,Consolas,monospace}
.row{display:flex;justify-content:space-between;gap:10px;padding:3px 0}
.row span:first-child{color:var(--mut)}
.row span:last-child{font-family:ui-monospace,Menlo,Consolas,monospace}
.btns{display:flex;flex-wrap:wrap;gap:6px}
button,select{background:#1f2630;color:var(--fg);border:1px solid var(--line);
border-radius:7px;padding:7px 11px;font-size:13px;cursor:pointer;font-family:inherit}
button:hover{border-color:var(--acc);color:var(--acc)}
button:active{transform:translateY(1px)}
select{flex:1;min-width:150px}
input[type=range]{width:100%;accent-color:var(--acc)}
.bar{height:5px;background:#0b0e12;border-radius:3px;overflow:hidden;margin-top:3px}
.bar i{display:block;height:100%;background:var(--acc)}
.pad{padding:6px 9px;border-radius:6px;background:#0b0e12;text-align:center;
font-family:ui-monospace,Menlo,Consolas,monospace;font-size:12px;border:1px solid var(--line)}
.pad.on{background:#0c2f18;border-color:var(--ok);color:var(--ok)}
.two{display:grid;grid-template-columns:1fr 1fr;gap:8px}
#log{font-family:ui-monospace,Menlo,Consolas,monospace;font-size:11px;color:var(--mut);
white-space:pre-wrap;word-break:break-all;max-height:90px;overflow:auto;margin-top:8px}
footer{color:var(--mut);font-size:11px;margin-top:16px;text-align:center}
</style></head><body><div class="wrap">

<header><h1>Desktop Robot</h1><span class="id" id="rid">-</span>
<span style="margin-left:auto"><span class="dot dead" id="live"></span>
<span id="livetxt">connecting</span></span></header>
<div class="sub">Local development dashboard. The robot runs independently of this page.</div>

<div class="grid">

<div class="card"><h2>Current</h2>
<div class="big" id="state">-</div>
<div class="row"><span>Emotion</span><span id="emo">-</span></div>
<div class="row"><span>Animation</span><span id="anim">-</span></div>
<div class="row"><span>Task</span><span id="task">-</span></div>
</div>

<div class="card"><h2>Expression</h2>
<div class="btns">
<button onclick="cmd('face','happy')">Happy</button>
<button onclick="cmd('face','sad')">Sad</button>
<button onclick="cmd('face','angry')">Angry</button>
<button onclick="cmd('face','surprised')">Surprised</button>
<button onclick="cmd('face','curious')">Curious</button>
<button onclick="cmd('face','neutral')">Neutral</button>
<button onclick="cmd('sleep')">Sleep</button>
<button onclick="cmd('wake')">Wake</button>
<button onclick="cmd('notification')">Notify</button>
</div></div>

<div class="card"><h2>Animation</h2>
<div class="btns"><select id="animsel"></select>
<button onclick="cmd('animation',document.getElementById('animsel').value)">Play</button>
</div>
<div class="btns" style="margin-top:8px">
<button onclick="cmd('next_task')">Next task</button>
<button onclick="cmd('task_action')">Task action</button>
</div></div>

<div class="card"><h2>Display &amp; Audio</h2>
<div class="row"><span>Brightness</span><span id="brv">-</span></div>
<input type="range" min="0" max="255" id="br"
 oninput="document.getElementById('brv').textContent=this.value"
 onchange="cmd('set_brightness',this.value)">
<div class="btns" style="margin-top:10px">
<button onclick="cmd('sound','notification')">Test buzzer</button>
<button onclick="cmd('sound','startup')">Startup</button>
<button onclick="cmd('sound','error')">Error</button>
</div></div>

<div class="card"><h2>Motion</h2>
<div class="row"><span>Chip</span><span id="imuchip">-</span></div>
<div class="row"><span>X</span><span id="ax">-</span></div>
<div class="row"><span>Y</span><span id="ay">-</span></div>
<div class="row"><span>Z</span><span id="az">-</span></div>
<div class="row"><span>Tilt</span><span id="tilt">-</span></div>
</div>

<div class="card"><h2>Touch</h2>
<div class="two">
<div><div class="pad" id="t1">GPIO1</div><div class="bar"><i id="t1b" style="width:0"></i></div></div>
<div><div class="pad" id="t2">GPIO8</div><div class="bar"><i id="t2b" style="width:0"></i></div></div>
</div></div>

<div class="card"><h2>Network</h2>
<div class="row"><span>Wi-Fi</span><span id="wifi">-</span></div>
<div class="row"><span>IP</span><span id="ip">-</span></div>
<div class="row"><span>Signal</span><span id="rssi">-</span></div>
<div class="row"><span>PC client</span><span id="tcp">-</span></div>
</div>

<div class="card"><h2>System</h2>
<div class="row"><span>Uptime</span><span id="up">-</span></div>
<div class="row"><span>Free heap</span><span id="heap">-</span></div>
<div class="row"><span>Min heap</span><span id="minheap">-</span></div>
<div class="row"><span>Frame rate</span><span id="fps">-</span></div>
<div class="row"><span>Firmware</span><span id="fw">-</span></div>
</div>

</div>
<div class="card" style="margin-top:12px"><h2>Last response</h2><div id="log">-</div></div>
<footer>Dashboard is a debug tool. Robot behaviour is decided on the ESP32.</footer>
</div>

<script>
var busy=false, fails=0;
function $(i){return document.getElementById(i)}
function secs(s){var h=Math.floor(s/3600),m=Math.floor(s%3600/60);
return h?h+"h "+m+"m":(m?m+"m "+(s%60)+"s":s+"s")}

function cmd(c,v){
  var u="/api/cmd?c="+encodeURIComponent(c);
  if(v!==undefined) u+="&v="+encodeURIComponent(v);
  fetch(u).then(function(r){return r.text()}).then(function(t){
    $("log").textContent=t.trim(); poll();
  }).catch(function(e){$("log").textContent="request failed: "+e});
}

function poll(){
  if(busy) return; busy=true;
  fetch("/status").then(function(r){return r.json()}).then(function(d){
    busy=false; fails=0;
    $("live").className="dot live"; $("livetxt").textContent="connected";
    $("rid").textContent=d.robot_id;
    $("state").textContent=d.state;
    $("emo").textContent=d.emotion;
    $("anim").textContent=d.animation;
    $("task").textContent=d.task+" / "+d.task_count;
    $("imuchip").textContent=d.imu.chip;
    $("ax").textContent=d.imu.x.toFixed(2);
    $("ay").textContent=d.imu.y.toFixed(2);
    $("az").textContent=d.imu.z.toFixed(2);
    $("tilt").textContent=d.imu.tilt;
    for(var k=1;k<=2;k++){
      var t=d.touch[k-1], el=$("t"+k);
      el.className="pad"+(t.pressed?" on":"");
      el.textContent=(k==1?"GPIO1":"GPIO8")+(t.pressed?" DOWN":"");
      $("t"+k+"b").style.width=Math.min(100,t.dev*250)+"%";
    }
    $("wifi").textContent=d.wifi?"connected":"offline";
    $("ip").textContent=d.ip;
    $("rssi").textContent=d.rssi+" dBm";
    $("tcp").textContent=d.tcp?"connected":"none";
    $("up").textContent=secs(d.uptime);
    $("heap").textContent=(d.free_heap/1024).toFixed(1)+" KB";
    $("minheap").textContent=(d.min_free_heap/1024).toFixed(1)+" KB";
    $("fps").textContent=d.fps+" fps";
    $("fw").textContent=d.firmware;
    var br=$("br"); if(document.activeElement!==br){br.value=d.brightness;}
    $("brv").textContent=d.brightness;
  }).catch(function(){
    busy=false;
    if(++fails>2){$("live").className="dot dead";$("livetxt").textContent="unreachable"}
  });
}

fetch("/api/catalog").then(function(r){return r.json()}).then(function(d){
  var s=$("animsel");
  d.animations.forEach(function(n){
    var o=document.createElement("option"); o.value=n; o.textContent=n; s.appendChild(o);
  });
});

poll(); setInterval(poll,700);
</script></body></html>)HTML";

#endif // WEB_DASHBOARD_PAGE_H
