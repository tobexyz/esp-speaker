// The page of the web UI (one file, no external resources: it must work on the setup network without internet). Same layout and style as the page of esp-musicvisualizer.
#pragma once
#include <Arduino.h>

static const char INDEX_HTML[] PROGMEM = R"HTML(<!doctype html>
<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Sendspin Speaker</title>
<style>
:root{color-scheme:light dark;--bg:#f4f5f7;--card:#fff;--fg:#1c1e22;--mut:#6a7079;--acc:#2d6cdf;--bd:#d9dce1;--ok:#1a9a5b;--bad:#d2402f}
@media(prefers-color-scheme:dark){:root{--bg:#14161a;--card:#1d2026;--fg:#e6e8ec;--mut:#98a0ab;--acc:#6b9bff;--bd:#2f343c;--ok:#3ccf88;--bad:#ff6b5a}}
*{box-sizing:border-box}body{margin:0;background:var(--bg);color:var(--fg);font:15px/1.45 system-ui,sans-serif}
header{padding:14px 16px;display:flex;align-items:center;gap:10px;flex-wrap:wrap}header h1{font-size:18px;margin:0;flex:1}
nav{display:flex;gap:4px;padding:0 12px;overflow-x:auto}nav button{border:0;background:none;color:var(--mut);padding:10px 12px;font:inherit;border-bottom:2px solid transparent;cursor:pointer}
nav button.on{color:var(--fg);border-color:var(--acc)}
main{max-width:720px;margin:0 auto;padding:12px 16px 40px}section{display:none}section.on{display:block}
.card{background:var(--card);border:1px solid var(--bd);border-radius:10px;padding:14px 16px;margin:12px 0}
.card h2{font-size:14px;margin:0 0 10px;color:var(--mut);text-transform:uppercase;letter-spacing:.05em}
.row{display:flex;align-items:center;gap:10px;margin:8px 0;flex-wrap:wrap}.row>label{flex:0 0 150px;color:var(--mut)}
.row input[type=text],.row input[type=password],.row input[type=number],.row select{flex:1;min-width:120px;padding:7px 9px;border:1px solid var(--bd);border-radius:6px;background:var(--bg);color:var(--fg);font:inherit}
.row input[type=range]{flex:1;min-width:120px}.row output{min-width:40px;text-align:right;color:var(--mut)}
button.b{background:var(--acc);color:#fff;border:0;border-radius:6px;padding:8px 14px;font:inherit;cursor:pointer}button.b.alt{background:none;color:var(--acc);border:1px solid var(--acc)}button.b.bad{background:var(--bad)}
.k{display:flex;justify-content:space-between;padding:4px 0;border-bottom:1px solid var(--bd)}.k:last-child{border:0}.k span:first-child{color:var(--mut)}.k span:last-child{text-align:right;word-break:break-all}
.dot{display:inline-block;width:9px;height:9px;border-radius:50%;background:var(--mut);margin-right:6px}.dot.ok{background:var(--ok)}
.net{display:flex;justify-content:space-between;padding:9px 4px;border-bottom:1px solid var(--bd);cursor:pointer}.net:hover{background:var(--bg)}
.msg{margin:8px 0;color:var(--mut)}.msg.err{color:var(--bad)}.msg.ok{color:var(--ok)}small{color:var(--mut)}
</style></head><body>
<header><h1 id="title">Sendspin Speaker</h1><span id="conn"><span class="dot" id="dot"></span><span id="connText">…</span></span></header>
<nav id="nav"><button data-t="status" class="on">Status</button><button data-t="audio">Audio</button><button data-t="wifi">Wi-Fi</button><button data-t="system">System</button></nav>
<main>
<section id="status" class="on">
 <div class="card"><h2>Music server</h2><div id="link"></div></div>
 <div class="card"><h2>Synchronisation</h2><div id="syn"></div></div>
 <div class="card"><h2>Audio</h2><div id="aud"></div></div>
 <div class="card"><h2>Device</h2><div id="dev"></div></div>
 <div class="card"><h2>Log</h2><pre id="log" style="margin:0;white-space:pre-wrap;font-size:12px;color:var(--mut)"></pre></div>
</section>
<section id="audio">
 <div class="card"><h2>Sound</h2>
  <div class="row"><label for="output">Output</label><select id="output"><option value="headphone">Headphones (3.5 mm jack)</option><option value="speaker">Loudspeakers (terminals)</option><option value="line">Line out (3.5 mm jack, fixed level)</option></select></div>
  <div class="row"><label for="volume">Volume</label><input id="volume" type="range" min="0" max="100"><output></output></div>
  <div class="row"><label for="muted">Mute</label><input id="muted" type="checkbox"></div>
  <div class="row"><label for="outputDelayMs">Output delay (ms)</label><input id="outputDelayMs" type="number" min="0" max="5000"></div>
  <small>The delay of what is behind the DAC (an external amplifier or wireless speakers). The server sends the music earlier by this time, so that it stays in step with other speakers.</small>
 </div>
 <div class="card"><h2>Test tone</h2>
  <div class="row"><button class="b alt" id="tl">Left</button><button class="b alt" id="tb">Both</button><button class="b alt" id="tr">Right</button></div>
  <small>A 1 kHz tone for one and a half seconds, at half of the full scale of the DAC. The speakers should answer on the side that is named.</small>
 </div>
 <div class="msg" id="smsg"></div>
</section>
<section id="wifi">
 <div class="card"><h2>Network</h2><div id="wnow" class="msg"></div>
  <div class="row"><button class="b alt" id="scan">Scan for networks</button></div><div id="nets"></div>
  <div class="row"><label for="ssid">Network name</label><input id="ssid" type="text" maxlength="32" autocapitalize="off" autocomplete="off"></div>
  <div class="row"><label for="pass">Password</label><input id="pass" type="password" maxlength="63" autocomplete="off"></div>
  <div class="row"><label></label><button class="b" id="wsave">Save and restart</button></div>
  <div class="msg" id="wmsg"></div>
  <small>After the restart the device joins this network; find it at its address or at <b id="hostline"></b>. If it cannot join, it opens its own network again.</small></div>
</section>
<section id="system">
 <div class="card"><h2>Device</h2>
  <div class="row"><label for="deviceName">Name</label><input id="deviceName" type="text" maxlength="32"></div>
  <div class="row"><label for="allowUnpaired">Allow any server</label><input id="allowUnpaired" type="checkbox"></div>
  <div class="row"><label for="webPassword">Web password</label><input id="webPassword" type="password" maxlength="64" placeholder="unchanged" autocomplete="new-password"></div>
  <small>The user name is <b>admin</b>. Leave the field empty to keep the password; type a new one and save to change it; to remove it, save a space-free empty value with the button below.</small>
  <div class="row"><label></label><button class="b" id="dsave">Save</button><button class="b alt" id="dclear">Remove password</button></div>
  <div class="msg" id="dmsg"></div>
  <small>A new name applies after a restart.</small></div>
 <div class="card"><h2>Maintenance</h2>
  <div class="row"><button class="b alt" id="reboot">Restart</button><button class="b bad" id="reset">Factory reset</button></div>
  <div class="row"><label for="fw">Firmware</label><input id="fw" type="file" accept=".bin"><button class="b alt" id="upd">Update</button></div>
  <div class="msg" id="mmsg"></div>
  <small>A factory reset erases the settings and the Wi-Fi network. Holding the BOOT button for 10 seconds does the same.</small></div>
</section>
</main>
<script>
const $=id=>document.getElementById(id);let S={},timer=null,pend={};
async function api(path,opt){const r=await fetch(path,opt);if(r.status===401){location.reload();throw new Error('auth')}return r}
async function jget(p){return (await api(p)).json()}
async function jpost(p,b){const r=await api(p,{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(b||{})});return {ok:r.ok,data:await r.json().catch(()=>({}))}}
function show(t){document.querySelectorAll('nav button').forEach(b=>b.classList.toggle('on',b.dataset.t===t));document.querySelectorAll('section').forEach(s=>s.classList.toggle('on',s.id===t));if(t==='wifi')scan()}
$('nav').onclick=e=>{if(e.target.dataset.t)show(e.target.dataset.t)};
const F=['output','volume','muted','outputDelayMs','deviceName','allowUnpaired'];
function fill(s){S=s;F.forEach(k=>{const e=$(k);if(!e||document.activeElement===e)return;if(e.type==='checkbox')e.checked=!!s[k];else e.value=s[k];const o=e.nextElementSibling;if(o&&o.tagName==='OUTPUT')o.textContent=s[k]});$('title').textContent=s.deviceName}
function msg(id,t,c){const e=$(id);e.textContent=t;e.className='msg '+(c||'')}
F.forEach(k=>{const e=$(k);if(!e||k==='deviceName'||k==='allowUnpaired')return;e.oninput=e.onchange=()=>{const v=e.type==='checkbox'?e.checked:(e.type==='range'||e.type==='number')?+e.value:e.value;const o=e.nextElementSibling;if(o&&o.tagName==='OUTPUT')o.textContent=v;pend[k]=v;clearTimeout(timer);timer=setTimeout(saveAudio,300)}});
async function saveAudio(){const p=pend;pend={};const r=await jpost('/api/settings',p);if(r.ok){msg('smsg','Saved','ok');fill(r.data.settings)}else msg('smsg',r.data.error||'Not saved','err')}
$('dsave').onclick=async()=>{const p={deviceName:$('deviceName').value,allowUnpaired:$('allowUnpaired').checked};if($('webPassword').value)p.webPassword=$('webPassword').value;const r=await jpost('/api/settings',p);if(r.ok){msg('dmsg',r.data.needsRestart?'Saved. Restart for the new name.':'Saved','ok');$('webPassword').value='';fill(r.data.settings);if(p.webPassword)setTimeout(()=>location.reload(),600)}else msg('dmsg',r.data.error||'Not saved','err')};
$('dclear').onclick=async()=>{const r=await jpost('/api/settings',{webPassword:''});msg('dmsg',r.ok?'The web UI is open now':(r.data.error||'Not saved'),r.ok?'ok':'err');if(r.ok)fill(r.data.settings)};
[['tl','left'],['tb','both'],['tr','right']].forEach(([id,channel])=>$(id).onclick=async()=>{const r=await jpost('/api/tone',{channel});msg('smsg',r.ok?'Playing the test tone':(r.data.error||'No tone'),r.ok?'ok':'err')});
$('reboot').onclick=async()=>{if(confirm('Restart the device?')){await jpost('/api/reboot');msg('mmsg','Restarting…','ok');setTimeout(()=>location.reload(),6000)}};
$('reset').onclick=async()=>{if(confirm('Erase all settings and the Wi-Fi network?')){await jpost('/api/reset');msg('mmsg','Erased. The device restarts and opens its own network.','ok')}};
$('upd').onclick=async()=>{const f=$('fw').files[0];if(!f){msg('mmsg','Choose a .bin file','err');return}const fd=new FormData();fd.append('firmware',f);msg('mmsg','Uploading…');try{const r=await api('/api/update',{method:'POST',body:fd});msg('mmsg',r.ok?'Updated. Restarting…':'The update failed',r.ok?'ok':'err');if(r.ok)setTimeout(()=>location.reload(),8000)}catch(e){msg('mmsg','The update failed','err')}};
async function scan(){$('nets').innerHTML='<div class="msg">Scanning…</div>';for(let i=0;i<12;i++){const r=await jget('/api/wifi/scan');if(!r.scanning){$('nets').innerHTML='';(r.networks||[]).sort((a,b)=>b.rssi-a.rssi).forEach(n=>{const d=document.createElement('div');d.className='net';d.innerHTML='<span></span><small></small>';d.firstChild.textContent=n.ssid||'(hidden)';d.lastChild.textContent=(n.secured?'🔒 ':'')+n.rssi+' dBm';d.onclick=()=>{$('ssid').value=n.ssid;$('pass').focus()};$('nets').appendChild(d)});if(!(r.networks||[]).length)$('nets').innerHTML='<div class="msg">No networks found.</div>';return}await new Promise(r=>setTimeout(r,1500))}$('nets').innerHTML='<div class="msg err">The scan did not finish.</div>'}
$('scan').onclick=scan;
$('wsave').onclick=async()=>{const ssid=$('ssid').value;if(!ssid){msg('wmsg','Enter the network name','err');return}const r=await jpost('/api/wifi',{ssid,password:$('pass').value});msg('wmsg',r.ok?'Saved. The device restarts and joins the network.':(r.data.error||'Not saved'),r.ok?'ok':'err')};
function kv(id,rows){$(id).innerHTML='';rows.forEach(([k,v])=>{const d=document.createElement('div');d.className='k';d.innerHTML='<span></span><span></span>';d.children[0].textContent=k;d.children[1].textContent=v;$(id).appendChild(d)})}
async function status(){try{const s=await jget('/api/status');const a=s.audio;
 const l=s.sendspin,y=s.sync;
 $('dot').className='dot'+(a.ready&&l.playback&&l.role?' ok':'');$('connText').textContent=!a.ready?'no sound output':l.playback&&l.role?'playing':l.connected?'connected':'waiting for a server';
 kv('link',[['State',l.phase],['Server',l.server||'–'],['Player role',l.role?'active':'no'],['Music playing',l.playback?'yes':'no'],['Clock synchronised',l.clock?'yes':'no'],['Format',l.streaming?(l.flac?'FLAC':'PCM'):'–'],['Chunks received',l.chunks],['Received / as PCM',l.wireKB+' KB / '+l.pcmKB+' KB'+(l.decodeErrors?' ('+l.decodeErrors+' did not decode)':'')],['Chunks dropped / overflow',l.dropped+' / '+l.overflow],['Buffer asked for (min.)',l.minBufferMs+' ms'],['Last connection ended',l.lastClose||'–'],['Device id',l.clientId],['Port',l.port]]);
 kv('syn',[['Output',y.playing?'in sync':'quiet'],['Sample rate',y.rate?y.rate+' Hz':'–'],['Queued',y.queuedMs+' ms'],['Error',(y.errorUs/1000).toFixed(2)+' ms'],['Corrections (frames added / dropped)',y.softInserted+' / '+y.softDropped],['Resynchronisations',y.resyncs],['Underruns',y.underruns],['Late frames dropped',y.lateDropped],['Server clock minus local',(y.offsetUs/1e6).toFixed(3)+' s'],['Last chunk ahead of server time',y.aheadMs+' ms']]);
 kv('aud',[['DAC',a.ready?'running':(a.error||'not started')],['Board',a.board],['Output',a.output==='speaker'?'loudspeakers':a.output==='headphone'?'headphones':'line out'],['Volume',a.muted?a.volume+' % (muted)':a.volume+' %'],['Sample rate',a.rate+' Hz'],['Blocks sent to I2S',a.blocks],['DMA events',a.dmaEvents],['Block lead / position',a.leadMs+' ms / '+a.position+' frames'],['Test tones started',a.tones],['DAC registers',a.diag||'–']]);
 kv('dev',[['Name',s.name],['Firmware',s.fw],['Network',s.wifi.ssid?s.wifi.ssid+' ('+s.wifi.rssi+' dBm)':(s.wifi.ap?'setup network '+s.wifi.ap:'–')],['Access point',s.wifi.bssid||'–'],['Address',s.wifi.ip],['Host name',s.wifi.host+'.local'],['Free memory',s.heap+' bytes'],['Free PSRAM',s.psram+' bytes'],['Uptime',Math.floor(s.uptime/60)+' min']]);
 $('log').textContent=(s.log||[]).slice().reverse().join('\n');
 $('wnow').textContent=s.wifi.ssid?'Connected to '+s.wifi.ssid:(s.wifi.ap?'Not connected. Setup network: '+s.wifi.ap:'Not connected');$('hostline').textContent=s.wifi.host+'.local'}catch(e){$('connText').textContent='no answer'}}
jget('/api/settings').then(fill);status();setInterval(status,2000);
</script></body></html>)HTML";
