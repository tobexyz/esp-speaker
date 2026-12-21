// The parts of the web page that are the speaker's own: the tabs Status and Audio, the Device card of the System tab and the script of them. The rest of the page
// (styles, header, Wi-Fi tab, Maintenance card, the common script) is in esp-device-kit (web_page.h there). Same layout and style as the page of esp-musicvisualizer.
#pragma once
#ifdef ARDUINO
#include <Arduino.h>
#endif

#include "pairing_page.h"  // esp-sendspin-device: the Pairing card of the System tab and its script
#include "web_page.h"

static const char kSpeakerNav[] PROGMEM = R"HTML(<button data-t="status" class="on">Status</button><button data-t="audio">Audio</button>)HTML";
static const char kSpeakerSections[] PROGMEM = R"HTML(<section id="status" class="on">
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
  <div class="row"><label for="gainDb">Extra gain (dB)</label><input id="gainDb" type="range" min="0" max="9"><output></output></div>
  <small>Raises the output of the 3.5 mm jack (headphones and line out) above the full volume, for an amplifier that needs more level. 0 is the default. Above about 6 dB loud music may distort: raise it only as far as you need and keep the volume of the amplifier in mind.</small>
  <div class="row"><label for="outputDelayMs">Output delay (ms)</label><input id="outputDelayMs" type="number" min="0" max="5000"></div>
  <small>The delay of what is behind the DAC (an external amplifier or wireless speakers). The server sends the music earlier by this time, so that it stays in step with other speakers.</small>
 </div>
 <div class="card"><h2>Test tone</h2>
  <div class="row"><button class="b alt" id="tl">Left</button><button class="b alt" id="tb">Both</button><button class="b alt" id="tr">Right</button></div>
  <small>A 1 kHz tone for one and a half seconds, at half of the full scale of the DAC. The speakers should answer on the side that is named.</small>
 </div>
 <div class="msg" id="smsg"></div>
</section>
)HTML";
static const char kSpeakerDeviceCard[] PROGMEM = R"HTML( <div class="card"><h2>Device</h2>
  <div class="row"><label for="deviceName">Name</label><input id="deviceName" type="text" maxlength="32"></div>
  <div class="row"><label for="allowUnpaired">Allow any server</label><input id="allowUnpaired" type="checkbox"></div>
  <div class="row"><label for="webPassword">Web password</label><input id="webPassword" type="password" maxlength="64" placeholder="unchanged" autocomplete="new-password"></div>
  <small>The user name is <b>admin</b>. Leave the field empty to keep the password; type a new one and save to change it; to remove it, save a space-free empty value with the button below.</small>
  <div class="row"><label></label><button class="b" id="dsave">Save</button><button class="b alt" id="dclear">Remove password</button></div>
  <div class="msg" id="dmsg"></div>
  <small>A new name applies after a restart.</small></div>
)HTML";
static const char kSpeakerScript[] PROGMEM = R"HTML(let S={},timer=null,pend={};
const F=['output','volume','muted','gainDb','outputDelayMs','deviceName','allowUnpaired'];
function fill(s){S=s;F.forEach(k=>{const e=$(k);if(!e||document.activeElement===e)return;if(e.type==='checkbox')e.checked=!!s[k];else e.value=s[k];const o=e.nextElementSibling;if(o&&o.tagName==='OUTPUT')o.textContent=s[k]});$('title').textContent=s.deviceName}
F.forEach(k=>{const e=$(k);if(!e||k==='deviceName'||k==='allowUnpaired')return;e.oninput=e.onchange=()=>{const v=e.type==='checkbox'?e.checked:(e.type==='range'||e.type==='number')?+e.value:e.value;const o=e.nextElementSibling;if(o&&o.tagName==='OUTPUT')o.textContent=v;pend[k]=v;clearTimeout(timer);timer=setTimeout(saveAudio,300)}});
async function saveAudio(){const p=pend;pend={};const r=await jpost('/api/settings',p);if(r.ok){msg('smsg','Saved','ok');fill(r.data.settings)}else msg('smsg',r.data.error||'Not saved','err')}
$('dsave').onclick=async()=>{const p={deviceName:$('deviceName').value,allowUnpaired:$('allowUnpaired').checked};if($('webPassword').value)p.webPassword=$('webPassword').value;const r=await jpost('/api/settings',p);if(r.ok){msg('dmsg',r.data.needsRestart?'Saved. Restart for the new name.':'Saved','ok');$('webPassword').value='';fill(r.data.settings);if(p.webPassword)setTimeout(()=>location.reload(),600)}else msg('dmsg',r.data.error||'Not saved','err')};
$('dclear').onclick=async()=>{const r=await jpost('/api/settings',{webPassword:''});msg('dmsg',r.ok?'The web UI is open now':(r.data.error||'Not saved'),r.ok?'ok':'err');if(r.ok)fill(r.data.settings)};
[['tl','left'],['tb','both'],['tr','right']].forEach(([id,channel])=>$(id).onclick=async()=>{const r=await jpost('/api/tone',{channel});msg('smsg',r.ok?'Playing the test tone':(r.data.error||'No tone'),r.ok?'ok':'err')});
async function status(){try{const s=await jget('/api/status');const a=s.audio;
 const l=s.sendspin,y=s.sync;
 $('dot').className='dot'+(a.ready&&l.playback&&l.role?' ok':'');$('connText').textContent=!a.ready?'no sound output':l.playback&&l.role?'playing':l.connected?'connected':'waiting for a server';
 kv('link',[['State',l.phase],['Server',l.server||'–'],['Session',l.awaitingGesture?'a server wants to pair: hold the BOOT button for 2 s':l.codeAttempt?'pairing with the code…':l.paired?'paired (long-term key)':'unpaired'],['Player role',l.role?'active':'no'],['Music playing',l.playback?'yes':'no'],['Clock synchronised',l.clock?'yes':'no'],['Format',l.streaming?(l.flac?'FLAC':'PCM'):'–'],['Chunks received',l.chunks],['Received / as PCM',l.wireKB+' KB / '+l.pcmKB+' KB'+(l.decodeErrors?' ('+l.decodeErrors+' did not decode)':'')],['Chunks dropped / overflow',l.dropped+' / '+l.overflow],['Buffer asked for (min.)',l.minBufferMs+' ms'],['Last connection ended',l.lastClose||'–'],['Device id',l.clientId],['Port',l.port]]);
 kv('syn',[['Output',y.playing?'in sync':'quiet'],['Sample rate',y.rate?y.rate+' Hz':'–'],['Queued',y.queuedMs+' ms'],['Error',(y.errorUs/1000).toFixed(2)+' ms'],['Corrections (frames added / dropped)',y.softInserted+' / '+y.softDropped],['Resynchronisations',y.resyncs],['Underruns',y.underruns],['Late frames dropped',y.lateDropped],['Server clock minus local',(y.offsetUs/1e6).toFixed(3)+' s'],['Last chunk ahead of server time',y.aheadMs+' ms']]);
 kv('aud',[['DAC',a.ready?'running':(a.error||'not started')],['Board',a.board],['Output',a.output==='speaker'?'loudspeakers':a.output==='headphone'?'headphones':'line out'],['Volume',a.muted?a.volume+' % (muted)':a.volume+' %'],['Sample rate',a.rate+' Hz'],['Blocks sent to I2S',a.blocks],['DMA events',a.dmaEvents],['Block lead / position',a.leadMs+' ms / '+a.position+' frames'],['Test tones started',a.tones],['DAC registers',a.diag||'–']]);
 kv('dev',[['Name',s.name],['Firmware',s.fw],['Network',s.wifi.ssid?s.wifi.ssid+' ('+s.wifi.rssi+' dBm)':(s.wifi.ap?'setup network '+s.wifi.ap:'–')],['Access point',s.wifi.bssid||'–'],['Address',s.wifi.ip],['Host name',s.wifi.host+'.local'],['Free memory',s.heap+' bytes'],['Free PSRAM',s.psram+' bytes'],['Uptime',Math.floor(s.uptime/60)+' min']]);
 $('log').textContent=(s.log||[]).slice().reverse().join('\n');
 $('wnow').textContent=s.wifi.ssid?'Connected to '+s.wifi.ssid:(s.wifi.ap?'Not connected. Setup network: '+s.wifi.ap:'Not connected');$('hostline').textContent=s.wifi.host+'.local'}catch(e){$('connText').textContent='no answer'}}
jget('/api/settings').then(fill);status();setInterval(status,2000);
)HTML";

static const kit::PageParts kSpeakerPage = {"ESP Speaker", kSpeakerNav, kSpeakerSections, kSpeakerDeviceCard, kSpeakerScript,
                                             sendspin_device::pairing_page::kCard, sendspin_device::pairing_page::kScript};
