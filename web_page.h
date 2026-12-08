// 設定網頁 App：ESP32 直接提供，手機或電腦用瀏覽器打開
// （WiFi 模式：http://claude-meter.local，或連 ESP32 的設定熱點後打開 http://192.168.4.1）
// 電腦端 ClaudeMeter App 裡面也是這一頁（pc/settings_page.html，內容相同）
// 吉祥物 GIF 的轉檔（偵測像素格子、去背、對齊、壓縮）在瀏覽器裡做，ESP32 只負責存和播
#pragma once
static const char WEB_PAGE[] PROGMEM = R"rawliteral(
<html lang="zh-Hant"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover">
<meta name="theme-color" content="#d97757"><meta name="mobile-web-app-capable" content="yes"><meta name="apple-mobile-web-app-capable" content="yes"><meta name="apple-mobile-web-app-status-bar-style" content="black-translucent"><meta name="apple-mobile-web-app-title" content="Claude Meter">
<title>用量顯示器設定</title>
<style>
:root{--bg:#0a0c10;--bg2:#10141a;--card:#141920cc;--card2:#181e26;--line:#262e38;--line2:#323c48;--ink:#eef0f3;--mute:#8b93a1;--acc:#d97757;--acc2:#f0a07a;--acc3:#b85c3e;--teal:#5ec8b8;--red:#ff6b6b;--amber:#ffb020;--r:16px;--ease:cubic-bezier(.2,.8,.2,1);--spring:cubic-bezier(.34,1.56,.64,1)}
*{box-sizing:border-box}html{scroll-behavior:smooth;scroll-padding-top:calc(var(--hh,58px) + 60px)}
body{margin:0;background:var(--bg);color:var(--ink);font:16px/1.55 system-ui,"PingFang TC","Microsoft JhengHei",sans-serif;min-height:100vh;overflow-x:hidden;-webkit-tap-highlight-color:transparent}
body::before,body::after{content:"";position:fixed;z-index:-1;width:60vmax;height:60vmax;border-radius:50%;filter:blur(90px);opacity:.16;pointer-events:none;animation:drift 26s ease-in-out infinite alternate}
body::before{background:var(--acc);top:-25vmax;left:-20vmax}
body::after{background:var(--teal);bottom:-30vmax;right:-25vmax;animation-delay:-13s;opacity:.1}
@keyframes drift{to{transform:translate(12vmax,8vmax) scale(1.15)}}
::selection{background:#d9775766}
::-webkit-scrollbar{width:10px;height:8px}::-webkit-scrollbar-thumb{background:#2a323c;border-radius:8px;border:2px solid var(--bg)}::-webkit-scrollbar-track{background:transparent}
header{position:sticky;top:0;z-index:4;display:flex;align-items:center;gap:12px;padding:12px 18px;color:#1a0f0a;font-weight:800;font-size:18px;background:linear-gradient(110deg,var(--acc3),var(--acc),var(--acc2),var(--acc),var(--acc3));background-size:300% 100%;animation:hue 12s linear infinite;box-shadow:0 6px 24px #d9775733}
@keyframes hue{to{background-position:300% 0}}
header .logo{width:34px;height:34px;flex:none;filter:drop-shadow(0 2px 3px #0004)}
header .logo .nd{transform-origin:20px 22px;animation:needle 3.2s var(--ease) infinite}
@keyframes needle{0%,100%{transform:rotate(-60deg)}45%{transform:rotate(48deg)}60%{transform:rotate(34deg)}}
header .tt{flex:1;line-height:1.15}header .tt small{display:block;font-size:11px;font-weight:600;letter-spacing:.14em;opacity:.7;text-transform:uppercase}
#live{display:flex;align-items:center;gap:7px;font-size:12px;font-weight:700;background:#1a0f0a22;padding:5px 10px 5px 8px;border-radius:99px;white-space:nowrap}
#live i{width:9px;height:9px;border-radius:50%;background:#7a5a4a;position:relative}
#live i::after{content:"";position:absolute;inset:0;border-radius:50%;background:inherit}
#live.ok i{background:#1f9d55}#live.ok i::after{animation:ping 1.8s ease-out infinite}
#live.bad i{background:#c0392b}
@keyframes ping{from{transform:scale(1);opacity:.8}to{transform:scale(2.8);opacity:0}}
.wrap{display:block}
nav#jump{position:sticky;top:var(--hh,58px);z-index:3;display:flex;gap:6px;padding:8px 10px;background:#0a0c10d9;backdrop-filter:blur(12px);-webkit-backdrop-filter:blur(12px);border-bottom:1px solid #ffffff0d}
nav#jump .grp{flex:1;min-width:0}
nav#jump a{display:block;color:var(--mute);text-decoration:none;border-radius:12px;transition:color .25s,background .25s,transform .2s var(--spring)}
nav#jump .tab{display:flex;flex-direction:column;align-items:center;gap:1px;padding:5px 4px;font-size:12.5px;font-weight:600;white-space:nowrap;border:1px solid transparent}
nav#jump .tab i{font-style:normal;font-size:18px;line-height:1.2}
nav#jump a:hover{color:var(--ink);background:#ffffff0a}nav#jump a:active{transform:scale(.94)}
nav#jump .on .tab{color:var(--acc2);background:#d977571f;border-color:#d9775755}
nav#jump .subs{display:none}
.pane{display:none}.pane.on{display:block;animation:fadeIn .35s var(--ease)}
@media(min-width:900px){
.wrap{display:grid;grid-template-columns:200px minmax(0,660px);gap:22px;justify-content:center;padding:0 18px}
nav#jump{flex-direction:column;align-self:start;top:calc(var(--hh,58px) + 14px);margin-top:14px;padding:10px;border:1px solid var(--line);border-radius:var(--r);background:#12171ecc}
nav#jump .tab{flex-direction:row;gap:10px;padding:9px 12px;font-size:15px}
nav#jump .on .subs{display:block;margin:2px 0 8px 22px;padding-left:12px;border-left:1px solid var(--line)}
nav#jump .subs a{font-size:13px;padding:4px 8px;border-radius:8px}
nav#jump .subs a.on{color:var(--ink);background:#ffffff0d}
main{margin:0;padding-left:0;padding-right:0}}
main{max-width:660px;margin:0 auto;padding:8px 14px 90px}
.card{position:relative;background:linear-gradient(180deg,#1a2029e6,#12171ee6);border:1px solid var(--line);border-radius:var(--r);padding:16px 18px;margin:14px 0;box-shadow:0 1px 0 #ffffff08 inset,0 10px 30px -12px #000a;transition:transform .35s var(--ease),border-color .35s,box-shadow .35s}
.card::before{content:"";position:absolute;inset:-1px;border-radius:inherit;padding:1px;background:linear-gradient(135deg,#d9775700,#d97757aa,#5ec8b800 60%);-webkit-mask:linear-gradient(#000 0 0) content-box,linear-gradient(#000 0 0);-webkit-mask-composite:xor;mask-composite:exclude;opacity:0;transition:opacity .4s;pointer-events:none}
.card:hover{border-color:var(--line2);box-shadow:0 1px 0 #ffffff0a inset,0 16px 40px -14px #000c}.card:hover::before{opacity:.8}
.fx .card.rv{opacity:0;transform:translateY(22px) scale(.985)}
.fx .card{transition:opacity .6s var(--ease),transform .6s var(--ease),border-color .35s,box-shadow .35s}
h2{display:flex;align-items:center;gap:10px;font-size:16px;margin:0 0 10px;color:var(--ink);letter-spacing:.02em}
h2[data-i]::before{content:attr(data-i);display:grid;place-items:center;width:32px;height:32px;flex:none;font-size:17px;border-radius:10px;background:linear-gradient(135deg,#d9775733,#5ec8b81f);box-shadow:0 0 0 1px #ffffff10 inset;transition:transform .4s var(--spring)}
.card:hover h2[data-i]::before{transform:rotate(-8deg) scale(1.1)}
h3{font-size:15px;margin:14px 0 2px}
.row{display:flex;justify-content:space-between;align-items:center;gap:10px;margin:12px 0 4px}
.row label{flex:1;color:#cfd4db}
.row b{font-variant-numeric:tabular-nums;min-width:64px;text-align:center;font-size:14px;color:var(--acc2);background:#d977571a;border:1px solid #d9775733;padding:1px 9px;border-radius:99px;transition:transform .25s var(--spring),background .25s}
.row b:empty{visibility:hidden}.row b.bump{transform:scale(1.14);background:#d977573a}
input[type=range]{-webkit-appearance:none;appearance:none;width:100%;height:30px;background:transparent;cursor:pointer;--p:50%;margin:2px 0}
input[type=range]::-webkit-slider-runnable-track{height:8px;border-radius:99px;background:linear-gradient(90deg,var(--acc3),var(--acc) calc(var(--p) - 2%),var(--acc2) var(--p),#252c35 var(--p))}
input[type=range]::-moz-range-track{height:8px;border-radius:99px;background:#252c35}
input[type=range]::-moz-range-progress{height:8px;border-radius:99px;background:linear-gradient(90deg,var(--acc3),var(--acc2))}
input[type=range]::-webkit-slider-thumb{-webkit-appearance:none;width:22px;height:22px;margin-top:-7px;border-radius:50%;background:#fff;border:4px solid var(--acc);box-shadow:0 2px 8px #0008,0 0 0 0 #d9775755;transition:transform .2s var(--spring),box-shadow .25s}
input[type=range]::-moz-range-thumb{width:14px;height:14px;border-radius:50%;background:#fff;border:4px solid var(--acc);box-shadow:0 2px 8px #0008;transition:transform .2s var(--spring)}
input[type=range]:hover::-webkit-slider-thumb{box-shadow:0 2px 8px #0008,0 0 0 7px #d9775730}
input[type=range]:active::-webkit-slider-thumb{transform:scale(1.2);box-shadow:0 2px 8px #0008,0 0 0 10px #d9775740}
input[type=range]:active::-moz-range-thumb{transform:scale(1.2)}
input[type=range]:focus-visible{outline:none}input[type=range]:focus-visible::-webkit-slider-thumb{box-shadow:0 0 0 4px #5ec8b866}
.seg{display:flex;gap:7px;flex-wrap:wrap}
.seg button,.btn{position:relative;overflow:hidden;font:inherit;font-size:15px;border:1px solid var(--line);background:linear-gradient(180deg,#1f262f,#1a2028);color:var(--ink);border-radius:11px;padding:8px 13px;min-height:42px;cursor:pointer;transition:transform .18s var(--spring),background .25s,border-color .25s,color .25s,box-shadow .25s}
.seg button:hover,.btn:hover{border-color:#3a4552;background:linear-gradient(180deg,#252d37,#1d242d);transform:translateY(-1px)}
.seg button:active,.btn:active{transform:scale(.95)}
.seg button.on{background:linear-gradient(135deg,var(--acc2),var(--acc) 55%,var(--acc3));color:#1a0f0a;border-color:transparent;font-weight:700;box-shadow:0 4px 16px -4px #d97757aa;animation:pop .35s var(--spring)}
@keyframes pop{0%{transform:scale(.9)}100%{transform:scale(1)}}
.btn.main{display:block;background:linear-gradient(135deg,var(--acc2),var(--acc) 50%,var(--acc3));color:#1a0f0a;border:0;font-weight:800;width:100%;font-size:16px;margin:10px 0 4px;box-shadow:0 8px 22px -8px #d97757cc;letter-spacing:.03em}
.btn.main::after{content:"";position:absolute;top:0;left:-60%;width:40%;height:100%;background:linear-gradient(100deg,transparent,#ffffff55,transparent);transform:skewX(-20deg);animation:sheen 3.6s ease-in-out infinite}
@keyframes sheen{0%,60%{left:-60%}100%{left:130%}}
.btn.main:hover{background:linear-gradient(135deg,#f6b08e,var(--acc2) 40%,var(--acc));box-shadow:0 12px 28px -8px #d97757}
.btn.small{min-height:34px;padding:4px 11px;font-size:14px}
.btn:disabled{opacity:.45;cursor:default;transform:none!important;filter:grayscale(.4)}.btn:disabled::after{display:none}
.rip{position:absolute;border-radius:50%;background:#ffffff59;transform:scale(0);animation:rip .6s ease-out forwards;pointer-events:none}
@keyframes rip{to{transform:scale(4);opacity:0}}
.note{color:var(--mute);font-size:13px;margin:6px 0}.note b{color:#c9ced6}.warn{color:var(--amber)}.err{color:var(--red)}
p.note.warn,div.note.warn{background:#ffb0200f;border:1px solid #ffb02033;border-left:3px solid var(--amber);padding:8px 10px;border-radius:10px;animation:fadeIn .4s var(--ease)}
p.note.err{background:#ff6b6b0f;border-left:3px solid var(--red);padding:6px 10px;border-radius:8px;animation:shake .4s}
@keyframes shake{25%{transform:translateX(-4px)}75%{transform:translateX(4px)}}
@keyframes fadeIn{from{opacity:0;transform:translateY(-4px)}}
.stat{display:grid;grid-template-columns:auto 1fr;gap:0;font-size:15px;border:1px solid var(--line);border-radius:12px;overflow:hidden;background:#0d1116}
.sgw{font-style:normal;white-space:nowrap}.sig{font-style:normal;display:inline-flex;align-items:flex-end;gap:2px;vertical-align:-1px;margin-right:4px}.sig i{width:4px;border-radius:1px;background:#3a4350}.sig i.on{background:#3ecf8e}
.stat span{padding:7px 12px;border-bottom:1px solid #1e252e}.stat span:nth-last-child(-n+2){border-bottom:0}
.stat span:nth-child(odd){color:var(--mute);font-size:13.5px;background:#ffffff05;display:flex;align-items:center}
.stat:not(:has(span)){padding:12px;color:var(--mute);display:block}
.stat:not(:has(span))::after{content:"";display:block;height:10px;margin-top:8px;border-radius:6px;background:linear-gradient(90deg,#1b2129,#2a323c,#1b2129);background-size:200% 100%;animation:shim 1.2s linear infinite}
@keyframes shim{to{background-position:-200% 0}}
input[type=text],input[type=password],select{font:inherit;padding:10px 12px;border-radius:11px;border:1px solid var(--line);background:#0d1116;color:var(--ink);margin:5px 0;transition:border-color .25s,box-shadow .25s}
input[type=text]:focus,input[type=password]:focus,select:focus{outline:none;border-color:var(--acc);box-shadow:0 0 0 3px #d9775733}
input[type=text],input[type=password]{width:100%}
#nets{margin:8px 0;border-radius:12px;overflow:hidden}#nets:not(:empty){border:1px solid var(--line)}
.net{display:flex;justify-content:space-between;align-items:center;padding:10px 12px;border-bottom:1px solid var(--line);cursor:pointer;transition:background .2s,padding .25s var(--ease);animation:fadeIn .35s var(--ease) both}
.net:nth-child(2){animation-delay:.04s}.net:nth-child(3){animation-delay:.08s}.net:nth-child(4){animation-delay:.12s}.net:nth-child(5){animation-delay:.16s}.net:nth-child(n+6){animation-delay:.2s}
.net:last-child{border-bottom:0}.net:hover{background:#d977571a;padding-left:18px}.net .note{margin:0}
.chk{display:flex;gap:8px 16px;flex-wrap:wrap}.chk label{display:flex;gap:8px;align-items:center;cursor:pointer}
.chk input{-webkit-appearance:none;appearance:none;flex:none;width:20px;height:20px;margin:0;border-radius:6px;border:1.5px solid #3a4552;background:#0d1116;display:grid;place-items:center;cursor:pointer;transition:background .2s,border-color .2s}
.chk input::after{content:"";width:5px;height:10px;border:solid #1a0f0a;border-width:0 2.5px 2.5px 0;transform:rotate(45deg) scale(0);margin-top:-2px;transition:transform .25s var(--spring)}
.chk input:checked{background:var(--acc);border-color:var(--acc)}.chk input:checked::after{transform:rotate(45deg) scale(1)}
.slots{display:grid;grid-template-columns:repeat(3,1fr);gap:8px}
.slot{border:1.5px dashed var(--line2);border-radius:13px;padding:8px;text-align:center;cursor:pointer;position:relative;background:#0f1318;transition:transform .25s var(--spring),border-color .25s,background .25s,box-shadow .25s}
.slot:hover{transform:translateY(-2px);border-color:#4a5666;box-shadow:0 8px 20px -10px #000}
.slot.has{border-style:solid;border-color:#2f3a46}.slot.drag{border-color:var(--acc);background:#d977571f;transform:scale(1.04);box-shadow:0 0 0 4px #d9775726}
.slot canvas{width:84px;height:84px;image-rendering:pixelated;display:block;margin:0 auto 4px;background:#07090c;border-radius:9px;box-shadow:0 0 0 1px #ffffff0d inset}
.slot .t{font-size:13px;font-weight:600}.slot .i{font-size:11px;color:var(--mute);min-height:16px;word-break:break-all}
.slot .x{position:absolute;top:4px;right:4px;border:0;background:#2a1b1b;color:var(--red);border-radius:8px;width:26px;height:26px;cursor:pointer;display:none;transition:transform .2s var(--spring),background .2s}
.slot .x:hover{background:#4a1f1f;transform:rotate(90deg)}
.slot.has .x{display:block}
.nudge{display:none;gap:3px;justify-content:center;margin-top:4px}.slot.has .nudge{display:flex}
.nudge button{font:inherit;font-size:13px;border:1px solid var(--line);background:#1d232b;color:var(--ink);border-radius:7px;width:25px;height:28px;padding:0;cursor:pointer;transition:transform .15s var(--spring),background .2s}
.nudge button:hover{background:#2a323c}.nudge button:active{background:var(--acc);color:#1a0f0a;transform:scale(.88)}
.pos{font-size:11px;color:var(--teal);min-height:14px}
.slot.trial{border:2px dashed var(--acc);background:#2a1d17;animation:trial 1.6s ease-in-out infinite}
@keyframes trial{50%{box-shadow:0 0 0 5px #d9775726}}
.tbar{display:none;gap:4px;justify-content:center;margin-top:6px}.slot.trial .tbar{display:flex}
.tbar button{font:inherit;font-size:13px;border:0;border-radius:8px;padding:5px 10px;cursor:pointer;transition:transform .15s var(--spring)}.tbar button:active{transform:scale(.92)}
.tbar .ok{background:var(--acc);color:#1a0f0a;font-weight:700}.tbar .no{background:#2a323c;color:var(--ink)}
#mirror{position:fixed;right:14px;bottom:14px;z-index:6;background:#141920eb;backdrop-filter:blur(14px);-webkit-backdrop-filter:blur(14px);border:1px solid var(--line2);border-radius:16px;padding:9px;box-shadow:0 20px 50px #000c,0 0 0 1px #d9775722;animation:mirrorIn .45s var(--spring)}
@keyframes mirrorIn{from{opacity:0;transform:translateY(30px) scale(.9)}}
#mirror canvas{display:block;width:320px;height:256px;image-rendering:pixelated;border-radius:8px;background:#000}
.mh{display:flex;gap:8px;align-items:center;margin-bottom:7px;font-size:13px}.mh b::before{content:"";display:inline-block;width:7px;height:7px;border-radius:50%;background:var(--red);margin-right:7px;vertical-align:1px;animation:blink 1.2s steps(2) infinite}
@keyframes blink{50%{opacity:.2}}
.mh span{color:var(--mute);flex:1}
.mh button{border:0;background:#2a323c;color:var(--ink);border-radius:8px;width:28px;height:26px;cursor:pointer;transition:background .2s,transform .2s var(--spring)}.mh button:hover{background:#c0392b;transform:rotate(90deg)}
#mnote{font-size:12px;color:var(--amber);min-height:0}
html[lang=en] header .tt small{display:none}
@media(max-width:560px){#mirror canvas{width:224px;height:179px}header .tt small{display:none}}
.prog{position:relative;height:12px;background:#0d1116;border:1px solid var(--line);border-radius:99px;overflow:hidden;margin:10px 0}
.prog i{display:block;height:100%;width:0;border-radius:99px;background:linear-gradient(90deg,var(--teal),#8fe3d6);background-size:200% 100%;transition:width .35s var(--ease);position:relative;box-shadow:0 0 12px #5ec8b866}
.prog i::after{content:"";position:absolute;inset:0;background:repeating-linear-gradient(-45deg,#ffffff2e 0 8px,transparent 8px 16px);background-size:22.6px 100%;animation:stripe .7s linear infinite}
@keyframes stripe{to{background-position:22.6px 0}}
#appLog{background:#06080b;border:1px solid #1b2129;border-radius:12px;padding:9px 11px;font:12px/1.5 Consolas,"DejaVu Sans Mono",monospace;color:#b5e6dc;max-height:240px;overflow:auto;white-space:pre-wrap;word-break:break-all;margin:8px 0 0;box-shadow:0 0 0 1px #000 inset}
#appLog:empty{display:none}
.applink{font-size:13px;color:var(--mute)}
details.dev{margin-top:14px;border-top:1px dashed var(--line2);padding-top:6px}
details.dev summary{cursor:pointer;color:var(--mute);font-size:14px;padding:6px 0;list-style:none;display:flex;align-items:center;gap:8px;transition:color .2s}
details.dev summary::-webkit-details-marker{display:none}
details.dev summary::before{content:"▸";display:inline-block;transition:transform .3s var(--spring);color:var(--acc)}
details.dev[open] summary::before{transform:rotate(90deg)}details.dev summary:hover{color:var(--ink)}
details.dev[open]>*:not(summary){animation:fadeIn .4s var(--ease)}
#flPort{flex:1;min-width:0}
.lb{display:flex;flex-direction:column;gap:6px;margin:4px 0 6px}
.lbr{display:grid;grid-template-columns:34px 1fr auto;gap:4px 10px;align-items:center;padding:9px 12px;border:1px solid var(--line);border-radius:12px;background:#0d1116;animation:fadeIn .4s var(--ease)}
.lbr.me{border-color:#5ec8b866;background:linear-gradient(90deg,#14302d,#0d1116 70%);box-shadow:0 0 0 1px #5ec8b822 inset}
.lbr .rk{grid-row:span 2;font-size:22px;text-align:center;font-weight:700;color:var(--mute);font-variant-numeric:tabular-nums}
.lbr .nm{font-weight:700;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}.lbr .nm small{color:var(--teal);font-weight:400;margin-left:6px}
.lbr .eat{display:inline-block;width:7px;height:7px;border-radius:50%;background:#3ddc84;margin-left:7px;vertical-align:2px;box-shadow:0 0 8px #3ddc84;animation:blink 1.2s steps(2) infinite}
.lbr .v{font-variant-numeric:tabular-nums;color:var(--acc2);font-weight:700;text-align:right}
.lbr .bars{grid-column:2/4;display:flex;gap:10px;font-size:12px;color:var(--mute);align-items:center}
.lbr .bars i{flex:1;height:5px;border-radius:9px;background:#1f262f;overflow:hidden;display:block}.lbr .bars i b{display:block;height:100%;border-radius:9px;transition:width .6s var(--ease)}
.lbe{padding:14px;text-align:center;color:var(--mute);border:1px dashed var(--line2);border-radius:12px}
#toast{position:fixed;bottom:22px;left:50%;z-index:9;transform:translate(-50%,24px) scale(.95);background:linear-gradient(135deg,#262f3a,#1c232c);border:1px solid #3a4552;padding:10px 18px;border-radius:14px;opacity:0;transition:opacity .3s,transform .45s var(--spring);pointer-events:none;max-width:90%;box-shadow:0 14px 36px -8px #000d;font-size:15px}
#toast[style*="opacity: 1"]{transform:translate(-50%,0) scale(1)}
#toast::before{content:"";display:inline-block;width:8px;height:8px;border-radius:50%;background:var(--acc);margin-right:10px;vertical-align:1px;box-shadow:0 0 8px var(--acc)}
#totop{position:fixed;left:16px;bottom:16px;z-index:5;width:42px;height:42px;border-radius:50%;border:1px solid var(--line2);background:#1a2029e6;color:var(--ink);font-size:18px;cursor:pointer;opacity:0;transform:translateY(16px);transition:opacity .3s,transform .35s var(--spring),background .2s;pointer-events:none}
#totop.show{opacity:1;transform:none;pointer-events:auto}#totop:hover{background:var(--acc);color:#1a0f0a}
/* ===== 手機版＋用量卡片＋語言按鈕 ===== */
#lang{font:inherit;font-size:12px;font-weight:800;color:#1a0f0a;background:#1a0f0a22;border:0;border-radius:99px;padding:5px 11px;min-height:30px;cursor:pointer;flex:none;transition:transform .2s var(--spring),background .2s}
#lang:hover{background:#1a0f0a38}#lang:active{transform:scale(.9)}
.gauges{display:grid;grid-template-columns:1fr 1fr;gap:12px}
.gauge{text-align:center;background:#0d1116;border:1px solid var(--line);border-radius:14px;padding:12px 8px 10px;--c:var(--teal)}
.gauge.lv1{--c:var(--amber)}.gauge.lv2{--c:var(--red)}.gauge.lvx{--c:#3a4552}
.ring{position:relative;max-width:150px;margin:0 auto}
.ring svg{display:block;width:100%;height:auto;transform:rotate(-90deg)}
.ring circle{fill:none;stroke-width:11}.ring .tr{stroke:#1c232c}
.ring .ar{stroke:var(--c);stroke-linecap:round;stroke-dasharray:301.6;stroke-dashoffset:301.6;filter:drop-shadow(0 0 5px var(--c));transition:stroke-dashoffset 1s var(--ease),stroke .4s}
.gauge.lvx .ar{filter:none}
.ring .gv{position:absolute;inset:0;display:grid;place-content:center;line-height:1.1}
.ring .gv b{font-size:34px;font-weight:800;font-variant-numeric:tabular-nums;letter-spacing:-.02em}.ring .gv b small{font-size:16px;opacity:.6;margin-left:1px}
.ring .gv span{font-size:12.5px;color:var(--mute);margin-top:2px}
.gauge .gr{font-size:13px;color:var(--mute);margin-top:8px;font-variant-numeric:tabular-nums;min-height:20px}
.gauge.lv1 .gr,.gauge.lv2 .gr{color:var(--c)}
.usemeta{display:flex;flex-wrap:wrap;gap:6px 16px;font-size:13.5px;color:var(--mute);margin:12px 2px 0}.usemeta:empty{display:none}
.usemeta b{color:var(--ink);font-weight:600;word-break:break-all}
#qrBox{display:flex;gap:16px;align-items:center;margin-top:10px;padding:14px;border:1px solid var(--line);border-radius:14px;background:#0d1116;animation:fadeIn .4s var(--ease)}
#qr{width:148px;height:148px;flex:none;image-rendering:pixelated;border-radius:10px;background:#fff}
#qrUrl{display:block;font-size:17px;color:var(--acc2);word-break:break-all;user-select:all;-webkit-user-select:all}
@media(max-width:560px){
header{gap:9px;padding:10px 12px;padding-top:calc(10px + env(safe-area-inset-top));font-size:16px}
header .logo{width:30px;height:30px}
main{padding:4px 10px calc(90px + env(safe-area-inset-bottom))}
.card{padding:14px 13px;margin:10px 0;border-radius:14px}
.gauges{gap:9px}.ring .gv b{font-size:30px}
.slots{gap:6px}.slot{padding:6px 4px}.slot canvas{width:76px;height:76px}
.nudge{grid-template-columns:repeat(3,1fr);gap:4px}.slot.has .nudge{display:grid}.nudge button{width:auto;height:32px;font-size:14px}
.tbar button{padding:7px 10px}
#mirror{left:8px;right:8px;bottom:calc(8px + env(safe-area-inset-bottom));padding:8px}
#mirror canvas{width:100%;height:auto;max-width:320px;margin:0 auto}
#qrBox{flex-direction:column;text-align:center}
#toast{bottom:calc(22px + env(safe-area-inset-bottom))}
#totop{bottom:calc(16px + env(safe-area-inset-bottom))}
}
@media(max-width:360px){#live span{display:none}#live{padding:7px}}
@media(hover:none){.card:hover,.slot:hover,.seg button:hover,.btn:hover{transform:none}.card:hover::before{opacity:0}}
@media(prefers-reduced-motion:reduce){*,*::before,*::after{animation-duration:.01ms!important;animation-iteration-count:1!important;transition-duration:.01ms!important}html{scroll-behavior:auto}}
</style></head><body>
<header><svg class="logo" viewBox="0 0 40 40" aria-hidden="true"><circle cx="20" cy="22" r="16" fill="#1a0f0a" opacity=".9"/><path d="M8 26a12 12 0 0 1 24 0" fill="none" stroke="#5ec8b8" stroke-width="3.5" stroke-linecap="round" stroke-dasharray="26 40"/><path d="M8 26a12 12 0 0 1 24 0" fill="none" stroke="#f0a07a" stroke-width="3.5" stroke-linecap="round" stroke-dasharray="0 27 12 40"/><g class="nd"><line x1="20" y1="22" x2="20" y2="11" stroke="#fff" stroke-width="2.5" stroke-linecap="round"/></g><circle cx="20" cy="22" r="3" fill="#fff"/></svg><div class="tt">用量顯示器設定<small>Claude Meter</small></div><div id="live"><i></i><span>連線中…</span></div><button id="lang" type="button" title="Switch to English" data-noi18n>EN</button></header>
<div class="wrap"><nav id="jump"></nav>
<main>
<section class="pane" id="p0" data-t="總覽" data-i="📊">
<div class="card" id="useCard"><h2 data-i="⏱️" data-n="用量">Claude 用量</h2>
<div class="gauges">
<div class="gauge lvx" id="g5"><div class="ring"><svg viewBox="0 0 120 120" aria-hidden="true"><circle class="tr" cx="60" cy="60" r="48"/><circle class="ar" cx="60" cy="60" r="48"/></svg><div class="gv"><b>--</b><span>5 小時</span></div></div><div class="gr">讀取中…</div></div>
<div class="gauge lvx" id="gw"><div class="ring"><svg viewBox="0 0 120 120" aria-hidden="true"><circle class="tr" cx="60" cy="60" r="48"/><circle class="ar" cx="60" cy="60" r="48"/></svg><div class="gv"><b>--</b><span>每週</span></div></div><div class="gr">讀取中…</div></div>
</div>
<div class="usemeta" id="useMeta"></div>
<div class="seg" id="qrRow" style="margin-top:10px"><button class="btn" id="qrBtn" type="button">📱 用手機打開</button></div>
<div id="qrBox" style="display:none"><canvas id="qr" width="1" height="1"></canvas><div><b id="qrUrl"></b><p class="note" id="qrNote"></p></div></div>
<p class="note" id="homeTip" style="display:none">小技巧：加到主畫面就像一個 App。iPhone：Safari 分享 → 加入主畫面；Android：Chrome 選單 → 加到主畫面。</p></div>

<div class="card"><h2 data-i="📊" data-n="狀態">狀態</h2><div class="stat" id="stat">讀取中…</div>
<div class="seg" style="margin-top:10px"><button class="btn mirrorBtn" type="button">📺 即時畫面</button></div>
<div class="seg" style="margin-top:10px"><button data-pg="0">第 1 頁</button><button data-pg="1">第 2 頁</button><button data-pg="2">第 3 頁</button><button data-pg="3">第 4 頁（系統）</button><button data-pg="4" id="pg5" style="display:none">第 5 頁（排行榜）</button><button data-pg="5" id="pg6" style="display:none">第 6 頁（電腦效能）</button></div></div>

<div class="card" id="lbCard"><h2 data-i="🏆" data-n="排行榜">排行榜（跟室友的顯示器連動）</h2>
<div class="lb" id="lbList"><div class="lbe">讀取中…</div></div>
<p class="note" id="lbNote"></p>
<div id="lbSet" style="display:none">
<div class="row"><label>參加排行榜</label></div><div class="seg" id="lbOn"><button data-v="1" type="button">開</button><button data-v="0" type="button">關</button></div>
<div class="row"><label>暱稱（顯示器螢幕只顯示英文、數字）</label></div><input type="text" id="lbName" maxlength="16" placeholder="例如 Willy" autocomplete="off">
<div class="row"><label>群組密語（選填：密語一樣的人才看得到彼此）</label></div><input type="text" id="lbGroup" maxlength="32" placeholder="例如 302寢" autocomplete="off">
<div class="row"><label>跨網路（朋友不在同一個 WiFi 也能比）</label></div><div class="seg" id="lbNet"><button data-v="1" type="button">開</button><button data-v="0" type="button">關</button></div>
<p class="note" id="lbNetSt"></p>
<div class="row"><label>排名依據</label></div><div class="seg" id="lbSort"><button data-v="u5" type="button">5 小時用量</button><button data-v="uw" type="button">每週用量</button><button data-v="td" type="button">今天的 token</button></div>
<div class="row"><label>找不到室友？手動填他們電腦的 IP（逗號分開）</label></div><input type="text" id="lbPeers" placeholder="192.168.1.23, 192.168.1.40" autocomplete="off">
<button class="btn main" id="lbSave" type="button">儲存</button>
<p class="note">打開後，這台電腦每 5 秒在<b>同一個網路</b>（同一個 WiFi、路由器或手機熱點）廣播一次：暱稱、5 小時 %、每週 %、今天的 token、是不是正在用。<b>不會</b>送出專案名稱、對話內容或登入資料。每個人都要在自己的 App 打開，互相才看得到；<b>跨網路</b>改成每 15 秒經過免費的公開中繼站（broker.emqx.io）交換，一定要設群組密語，內容用密語加密，中繼站只看得到亂碼，朋友填一樣的密語就會出現在同一張榜上；顯示器會多一頁「排行榜」，按按鈕就切得到。<br>第一次打開時 Windows 可能跳出防火牆視窗，請按「允許」（私人網路）。學校、宿舍的 WiFi 常常擋住裝置互連：廣播找不到人時，填上室友電腦的 IP 再試；還是不行就大家連同一支手機的熱點。<span id="lbMyIp"></span></p></div></div>
</section>
<section class="pane" id="p1" data-t="螢幕外觀" data-i="🖥️">
<div class="card"><h2 data-i="🕹️" data-n="畫面樣式">畫面樣式</h2>
<h3>第 1 頁錶盤主題</h3>
<div class="seg" data-seg="dial"><button data-v="0">📊 經典</button><button data-v="1">⏲️ 指針</button><button data-v="2">⭕ 圓環</button><button data-v="3">👾 像素風</button><button data-v="4">📻 復古 VU</button><button data-v="5">🔢 極簡大字</button></div>
<p class="note">點下去螢幕會跳到第 1 頁，指針從 0 掃上來。指針和 VU 表有彈簧阻尼，用量變化時會甩一下再停住；圓環外圈是 5 小時、內圈是每週；像素風的 HP 血條是「還剩多少」。</p>
<h3>第 3 頁版面</h3>
<div class="seg" data-seg="p3"><button data-v="0">原本</button><button data-v="1">A 倒數</button><button data-v="2">B 圓環</button><button data-v="3">C1 上下兩條</button><button data-v="4">C2 兩張卡</button></div>
<p class="note">點下去螢幕會自動跳到第 3 頁，馬上看得到效果。</p>
<h3>字型</h3>
<div class="seg" data-seg="fst"><button data-v="0">預設</button><button data-v="1">像素風</button><button data-v="2">7 段 LCD</button><button data-v="3">打字機</button><button data-v="4">圓潤</button><button data-v="5">科幻</button></div>
<div class="row"><label>套用到</label></div>
<div class="seg" data-seg="fsc"><button data-v="0">只換大數字</button><button data-v="1">全部文字</button></div>
<p class="note">換了以後比原本寬的字會自動縮小一號，版面不會被撐開。7 段 LCD 只有數字，英文維持原本的字；7 段和科幻的小字也維持原本的（太小看不清楚）。</p></div>

<div class="card"><h2 data-i="🎬" data-n="轉場">換頁轉場</h2>
<div class="seg" data-seg="trans"><button data-v="0">無</button><button data-v="1">推移</button><button data-v="2">往上推</button><button data-v="3">滑入覆蓋</button><button data-v="4">淡入淡出</button><button data-v="5">百葉窗</button><button data-v="6">像素溶解</button><button data-v="7">圓形展開</button><button data-v="8">CRT 關機</button><button data-v="9">隨機</button></div>
<div class="row"><label>轉場時間</label><b id="v_tms"></b></div><input type="range" min="120" max="1500" step="20" data-k="tms">
<p class="note">選了螢幕會自動換一頁給你看。CRT 關機會用兩倍時間（先關再開）。</p></div>

<div class="card"><h2 data-i="☀️" data-n="亮度和畫質">亮度和畫質</h2>
<div class="row"><label>平常亮度</label><b id="v_bri"></b></div><input type="range" min="1" max="100" data-k="bri">
<div class="row"><label>飽和度</label><b id="v_sat"></b></div><input type="range" min="50" max="250" step="5" data-k="sat">
<div class="row"><label>對比</label><b id="v_con"></b></div><input type="range" min="70" max="180" step="5" data-k="con">
<div class="row"><label>面板 Gamma 曲線</label></div><div class="seg" data-seg="gam"><button data-v="0">預設</button><button data-v="1">1</button><button data-v="2">2</button><button data-v="3">3</button><button data-v="4">4</button></div>
<div class="row"><label>背景</label></div><div class="seg" data-seg="blk"><button data-v="1">純黑</button><button data-v="0">深灰</button></div>
<div class="row"><label>畫面方向</label></div><div class="seg" data-seg="rot"><button data-v="1">正常</button><button data-v="3">上下顛倒</button></div></div>
</section>
<section class="pane" id="p2" data-t="吉祥物" data-i="🦊">
<div class="card"><h2 data-i="🦊" data-n="吉祥物">吉祥物位置和大小</h2>
<div class="row"><label>大小</label><b id="v_zoom"></b></div><input type="range" min="80" max="160" step="5" data-k="zoom">
<div class="row"><label>左右位置</label><b id="v_cx"></b></div><input type="range" min="108" max="152" data-k="cx">
<div class="row"><label>上下位置（正數往下）</label><b id="v_oy"></b></div><input type="range" min="-24" max="24" data-k="oy">
<p class="note">往下太多會壓到下面的文字，往上會被橘色標題列切掉；縮小一點就有更多空間可以移。</p>
<div class="row"><label>花樣什麼時候換</label></div><div class="seg" data-seg="vsw"><button data-v="1">按按鈕換頁時</button><button data-v="0">隨機</button></div>
<div id="vchBox"><div class="row"><label>隨機換花樣的機率</label><b id="v_vch"></b></div><input type="range" min="0" max="100" step="5" data-k="vch"></div></div>

<div class="card"><h2 data-i="🎞️" data-n="GIF">吉祥物動作（換成自己的 GIF）</h2>
<div class="seg" style="margin:4px 0 8px"><button class="btn mirrorBtn" type="button">📺 打開即時畫面</button></div>
<p class="note">點欄位選圖，或直接把 GIF 拖進去：螢幕會先<b>試播</b>，用 ◀ ▶ ▲ ▼ 調位置、－ ＋ 調大小，滿意按「儲存」才換上，按「取消」就回到原本的。轉檔在這個網頁裡做好再傳給顯示器，背景會自動去掉，頭上的特效（例如 zzz）會留著。每個動作最多 3 段：<b>主動作</b>平常播，<b>花樣 2、3</b> 偶爾出現。整個動作都空著就用小橘狐。</p>
<div class="row"><label>PNG / JPG 這種靜態圖：一張圖由左到右切成幾格</label><select id="strip"><option>1</option><option>2</option><option>3</option><option selected>4</option><option>6</option><option>8</option></select></div>
<div id="slotBox"></div>
<p class="note" id="fsInfo"></p></div>

<div class="card"><h2 data-i="🧠" data-n="情緒和睡覺">情緒和睡覺</h2>
<div class="row"><label>用量到多少會緊張</label><b id="v_wpct"></b></div><input type="range" min="50" max="100" data-k="wpct">
<div class="row"><label>哪幾頁會緊張</label></div>
<div class="chk"><label><input type="checkbox" data-wp="0">第 1 頁</label><label><input type="checkbox" data-wp="1">第 2 頁</label><label><input type="checkbox" data-wp="2">第 3 頁</label><label><input type="checkbox" data-wp="3">第 4 頁</label><label><input type="checkbox" data-wp="4">第 5 頁</label><label><input type="checkbox" data-wp="5">第 6 頁</label></div>
<div class="row"><label>閒置多久休眠（吉祥物睡覺＋螢幕變暗）</label><b id="v_slp"></b></div><input type="range" min="1" max="60" data-k="slp">
<div class="row"><label>暗屏時按一下按鈕，亮多久</label><b id="v_wake"></b></div><input type="range" min="5" max="300" step="5" data-k="wake">
<p class="note">螢幕暗著（吉祥物睡覺、電腦沒開也是）時，按一下只會把螢幕叫亮，不會換頁；亮著的時候再按才換頁。</p>
<div class="row"><label>用量衝到 100% 時跳 GAME OVER</label></div>
<div class="seg" data-seg="gov"><button data-v="1">開</button><button data-v="0">關</button><button class="btn" id="goTest" type="button">現在試一次</button></div>
<div class="row"><label>吉祥物睡著時</label><b id="v_sbr"></b></div><input type="range" min="0" max="100" data-k="sbr">
<p class="note">睡著時設 0 就是關掉背光。</p></div>
</section>
<section class="pane" id="p3" data-t="連線與更新" data-i="📶">
<div class="card"><h2 data-i="📶" data-n="WiFi">WiFi</h2>
<p class="note">在宿舍：把筆電的「行動熱點」打開，頻段選 <b>2.4 GHz</b>（ESP32 只能連 2.4 GHz），再從下面選它。</p>
<button class="btn" id="scan">掃描附近的 WiFi</button>
<div id="nets"></div>
<input type="text" id="ssid" placeholder="WiFi 名稱" autocomplete="off">
<input type="password" id="pass" placeholder="WiFi 密碼">
<button class="btn main" id="savewifi">儲存並連線</button>
<p class="note" id="wifimsg"></p></div>

<div class="card"><h2 data-i="🔌" data-n="開機">開機預設連線方式</h2>
<div class="seg" data-seg="mode"><button data-v="0">USB 有線</button><button data-v="1">WiFi</button></div>
<p class="note">開機選單會先停在這個選項，8 秒沒按按鈕就用它。</p>
<button class="btn" id="reboot">重新開機</button></div>


<div class="card" id="appCard" style="display:none"><h2 data-i="💻" data-n="電腦端">電腦端（ClaudeMeter App）</h2>
<div class="stat" id="appStat">讀取中…</div>
<div class="seg" style="margin-top:10px"><button class="btn" id="appPoll" type="button">立即更新用量</button><button class="btn" id="appLogin" type="button">登入 Claude</button><button class="btn" id="appFolder" type="button">打開資料夾</button></div>
<div class="row"><label>使用中多久更新用量（閒著時 5 分鐘一次）</label><b id="v_ufast"></b></div><input type="range" min="30" max="300" step="10" id="ufast">
<div class="row"><label>開機自動啟動</label></div><div class="seg" id="autoSeg"><button data-a="1">開</button><button data-a="0">關</button></div>
<div class="row"><label>從 Claude Code 狀態列取得用量</label></div><div class="seg" id="slSeg"><button data-a="1">開</button><button data-a="0">關</button></div>
<p class="note">開著時 App 會在 Claude Code 加一個狀態列（顯示 5h / 7d 用量），Claude Code 在跑時用量即時更新、不會被限流。你已經有自己的狀態列就不會動它。只用 Claude App／網頁版時照舊問用量 API。</p>
<div class="row"><label>第 6 頁：電腦效能（CPU / RAM / GPU）</label></div><div class="seg" id="pcSeg"><button data-a="1">開</button><button data-a="0">關</button></div>
<p class="note">關掉就不送，顯示器按鈕會跳過這一頁。CPU 溫度想要更準：開著 <a href="https://github.com/LibreHardwareMonitor/LibreHardwareMonitor" target="_blank" rel="noopener">LibreHardwareMonitor</a>，在選單打開 Options → Remote Web Server，App 會自動改用它的數字。</p>
<div class="row"><label>記錄</label><span class="applink" id="appLink"></span></div><div id="appLog"></div>
<details class="dev" id="devOpt"><summary>開發者選項（改程式的人才需要）</summary>
<div class="row"><label>從原始碼編譯韌體</label></div>
<div class="seg"><button class="btn" id="fwBuild" type="button">🔧 編譯並更新韌體</button><button class="btn" id="fwOnly" type="button">只輸出 .bin</button></div>
<p class="note" id="fwMsg">要先裝 Arduino IDE 2、esp32 套件 2.0.17、TFT_eSPI（改好 User_Setup.h）。每次都會在 claude_meter\firmware 存 .bin、_full.bin（第一次燒錄用）和那一版的原始碼。</p>
<div class="prog" id="fwProg" style="display:none"><i></i></div>
<div id="fwTail" class="note" style="font-family:Consolas,monospace;white-space:pre-wrap"></div></details></div>

<div class="card" id="updCard" style="display:none"><h2 data-i="🔄" data-n="App 更新">App 更新</h2>
<p class="note" id="updMsg">查詢中…</p>
<div class="seg"><button class="btn main" id="updGo" type="button" style="display:none">⬇️ 更新 App</button><button class="btn" id="updChk" type="button">檢查新版</button></div>
<div class="prog" id="updProg" style="display:none"><i></i></div>
<p class="note">從 GitHub 下載新的 ClaudeMeter.exe（新版韌體也包在裡面），自己換掉再重開，設定和記錄都會留著。App 開著時每 12 小時會自己查一次。更新完再到下面「更新韌體」按一下，顯示器就是同一版。</p></div>

<div class="card" id="flashCard" style="display:none"><h2 data-i="⚡" data-n="更新韌體">更新韌體</h2>
<p class="note">第一次燒錄、之後的更新都用這裡，<b>不用裝 Arduino IDE</b>。App 會自己選方法：顯示器連得上（WiFi 或 USB）就用 <b>OTA</b> 直接更新；新的板子、舊的分割表、或 OTA 不成功，就改用 <b>USB 線完整燒錄</b>。兩種 .bin（_full 或只有程式的）都可以選。</p>
<div class="row"><label style="flex:0 0 auto">序列埠</label><select id="flPort"><option value="auto">偵測中…</option></select><button class="btn small" id="flRescan" type="button">重新偵測</button></div>
<div id="flDrv" class="note warn" style="display:none"></div>
<div class="row"><label>韌體來源</label></div>
<div class="seg" id="flSrc"><button data-s="bundled" type="button">內附<span id="flBver"></span></button><button data-s="github" type="button">GitHub 最新版<span id="flGver"></span></button><button data-s="file" type="button">選擇檔案…</button></div>
<p class="note" id="flSrcNote"></p>
<input type="file" id="flFile" accept=".bin" style="display:none">
<div class="chk" style="margin:8px 0"><label><input type="checkbox" id="flUsb">一律用 USB 線完整燒錄</label><label><input type="checkbox" id="flErase">全部清除再燒（WiFi、設定、自訂 GIF 都會清掉；燒完怪怪的才勾）</label></div>
<button class="btn main" id="flGo" type="button">⚡ 更新韌體</button>
<div class="prog" id="flProg" style="display:none"><i></i></div>
<p class="note" id="flMsg"></p>
<div id="flTail" class="note" style="font-family:Consolas,monospace;white-space:pre-wrap"></div></div>

<div class="card" id="otaCard"><h2 data-i="📡" data-n="OTA">韌體更新（不用插線）</h2>
<p class="note">選 GitHub Releases 下載的 <b>claude_meter_vX.bin</b>（不是 _full.bin），或 App 編譯輸出在 firmware 資料夾的同名檔案。用 Arduino IDE 的話：<b>草稿碼 → 匯出已編譯的二進位檔</b>，選 build 資料夾裡的 <b>claude_meter.ino.bin</b>。不要選 bootloader、partitions、merged、_full 那幾個。</p>
<p class="note warn" id="otaWarn" style="display:none">目前的 Partition Scheme 沒有更新用的空間：先用 USB 燒一次，Tools → Partition Scheme 選「Default 4MB with spiffs」。</p>
<input type="file" id="otaFile" accept=".bin" style="display:none">
<button class="btn main" id="otaBtn">選擇 .bin 並更新</button>
<div class="prog" id="otaProg" style="display:none"><i></i></div>
<p class="note" id="otaMsg"></p></div>
</section>
</main></div>
<div id="mirror" style="display:none"><div class="mh"><b>即時畫面</b><span id="mfps"></span><button id="mclose" title="關閉">✕</button></div><canvas id="mcv" width="160" height="128"></canvas><div id="mnote"></div></div>
<div id="toast"></div>
<button id="totop" type="button" title="回到最上面">↑</button>
<script>
// ===== 中文 / English 切換 =====
// 網頁原本就是中文寫的；切到英文時，把畫面上的中文文字（包含程式後來才產生的）照下面的對照表換掉，切回中文再還原。
// 新增文字時：在 EN 加一行「中文: 英文」；有數字或名稱夾在中間的句子放在 RX（正規表示式）。
{
const EN={
'用量顯示器設定':'Meter Settings','Claude 用量顯示器':'Claude Meter','連線中…':'Connecting…','已連線':'Connected','沒連上':'Offline',
'Claude 用量':'Claude usage','用量':'Usage','5 小時':'5-hour','每週':'Weekly','分':'min','秒':'s','📱 用手機打開':'📱 Open on phone',
'小技巧：加到主畫面就像一個 App。iPhone：Safari 分享 → 加入主畫面；Android：Chrome 選單 → 加到主畫面。':'Tip: add this page to your home screen and it works like an app. iPhone: Safari Share → Add to Home Screen; Android: Chrome menu → Add to Home screen.',
// 電腦端卡片
'電腦端':'PC App','電腦端（ClaudeMeter App）':'PC side (ClaudeMeter App)','讀取中…':'Loading…','立即更新用量':'Refresh usage now','登入 Claude':'Log in to Claude','打開資料夾':'Open folder',
'使用中多久更新用量（閒著時 5 分鐘一次）':'Usage refresh while active (every 5 min when idle)','開機自動啟動':'Start with Windows','開':'On','關':'Off','記錄':'Log',
'開發者選項（改程式的人才需要）':'Developer options (only if you edit the code)','從原始碼編譯韌體':'Build firmware from source','🔧 編譯並更新韌體':'🔧 Build & update firmware','只輸出 .bin':'Export .bin only',
'要先裝 Arduino IDE 2、esp32 套件 2.0.17、TFT_eSPI（改好 User_Setup.h）。每次都會在 claude_meter\\firmware 存 .bin、_full.bin（第一次燒錄用）和那一版的原始碼。':'Needs Arduino IDE 2, esp32 core 2.0.17 and TFT_eSPI (with the edited User_Setup.h). Every build saves the .bin, the _full.bin (for first-time flashing) and that version\'s source in claude_meter\\firmware.',
'顯示器':'Display','5 小時 / 每週':'5-hour / weekly','App / 網頁版':'App / web','登入':'Login','下次更新':'Next refresh','馬上更新用量':'Refreshing usage now',
// 更新韌體
'更新韌體':'Firmware update','⚡ 更新韌體':'⚡ Update firmware','第一次燒錄、之後的更新都用這裡，':'Use this for the first flash and every later update — ','不用裝 Arduino IDE':'no Arduino IDE needed',
'。App 會自己選方法：顯示器連得上（WiFi 或 USB）就用':'. The App picks the method: if it can reach the display (WiFi or USB) it uses','直接更新；新的板子、舊的分割表、或 OTA 不成功，就改用':'; for a new board, an old partition table or a failed OTA it falls back to a',
'USB 線完整燒錄':'full USB flash','。兩種 .bin（_full 或只有程式的）都可以選。':'. Either .bin works (_full or app-only).','序列埠':'Serial port','偵測中…':'Detecting…','重新偵測':'Rescan','韌體來源':'Firmware source','內附':'Bundled','GitHub 最新版':'Latest on GitHub','選擇檔案…':'Choose file…',
'一律用 USB 線完整燒錄':'Always do a full USB flash','全部清除再燒（WiFi、設定、自訂 GIF 都會清掉；燒完怪怪的才勾）':'Erase everything first (clears WiFi, settings and custom GIFs; only if things act weird after flashing)',
'沒有偵測到 ESP32':'No ESP32 found','下載驅動':'Download driver','打開裝置管理員':'Open Device Manager','下載 CP210x 驅動':'CP210x driver','CH340 驅動':'CH340 driver','偵測到 ':'Found ',
'沒有偵測到 ESP32 的 USB 序列埠：':'No ESP32 USB serial port found:','① 確認 USB 線插好，而且是':'① Check the USB cable is plugged in and is a ','能傳資料的線':'data cable','（有些線只能充電）':' (some cables only charge)',
'② 插了還是沒有，多半是沒裝':'② Still nothing? The','CP210x 驅動':'CP210x driver','（ESP32 DevKit 常見的 USB 晶片；如果板子上的晶片寫 CH340，就裝 CH340 驅動）':' is probably missing (the usual USB chip on ESP32 DevKits; if the chip on your board says CH340, install the CH340 driver)',
'先選韌體來源':'Pick a firmware source first','這個 App 沒有內附韌體':'This App has no bundled firmware','這個 App 沒有內附韌體，改選 GitHub 最新版或自己選檔案。':'This App has no bundled firmware. Use the latest on GitHub or choose a file.','選一個 .bin 檔（建議 _full.bin）。':'Choose a .bin file (_full.bin recommended).',
'要更新顯示器的韌體嗎？':'Update the display\'s firmware?','方法：USB 線完整燒錄':'Method: full USB flash','方法：能用 OTA 就用 OTA，不行再用 USB 線完整燒錄':'Method: OTA if possible, otherwise a full USB flash','（會全部清除：WiFi、設定、自訂 GIF）':'(Erases everything: WiFi, settings, custom GIFs)','（WiFi、設定、自訂 GIF 會保留）':'(WiFi, settings and custom GIFs are kept)','大約 30 秒～3 分鐘，過程中不要拔線。':'Takes about 30 s to 3 min. Don\'t unplug the cable.',
'要編譯目前資料夾裡的程式，然後直接更新顯示器嗎？更新時不要拔電。':'Build the code in this folder and update the display now? Don\'t unplug it during the update.','沒辦法開始':'Couldn\'t start','更新完成！':'Update complete!',
// 狀態
'狀態':'Status','📺 即時畫面':'📺 Live view','即時畫面':'Live view','第 1 頁':'Page 1','第 2 頁':'Page 2','第 3 頁':'Page 3','第 4 頁':'Page 4','第 4 頁（系統）':'Page 4 (system)',
'WiFi':'WiFi','電腦':'PC','正在吃':'Working on','沒有':'Nothing','累計 token':'Total tokens','—（電腦端還沒送）':'— (not sent by the PC yet)','運行時間':'Uptime','畫面':'Screen','記憶體':'Memory','韌體':'Firmware','未連線':'Not connected','還沒連過':'Never connected','沒有連上':'Not connected',
'連不上顯示器':'Can\'t reach the display','看螢幕！':'Look at the screen!',
// 字型
'字型':'Font','預設':'Default','像素風':'Pixel','7 段 LCD':'7-seg LCD','打字機':'Typewriter','圓潤':'Rounded','科幻':'Sci-fi','套用到':'Apply to','只換大數字':'Big numbers only','全部文字':'All text',
'換了以後比原本寬的字會自動縮小一號，版面不會被撐開。7 段 LCD 只有數字，英文維持原本的字；7 段和科幻的小字也維持原本的（太小看不清楚）。':'Fonts wider than the original drop one size automatically so the layout never overflows. 7-seg LCD only has digits, so letters keep the original font; small text also stays in the original font for 7-seg and Sci-fi (too small to read otherwise).',
// 版面、轉場
'版面':'Layout','第 3 頁版面':'Page 3 layout','原本':'Original','A 倒數':'A Countdown','B 圓環':'B Rings','C1 上下兩條':'C1 Two bars','C2 兩張卡':'C2 Two cards','點下去螢幕會自動跳到第 3 頁，馬上看得到效果。':'Tapping one jumps the screen to page 3 so you see it right away.',
'轉場':'Transition','換頁轉場':'Page transition','無':'None','推移':'Push','往上推':'Push up','滑入覆蓋':'Slide over','淡入淡出':'Fade','百葉窗':'Blinds','像素溶解':'Pixel dissolve','圓形展開':'Circle reveal','CRT 關機':'CRT off','隨機':'Random','轉場時間':'Transition time',
'選了螢幕會自動換一頁給你看。CRT 關機會用兩倍時間（先關再開）。':'Picking one flips the screen to the next page so you can see it. CRT off takes twice as long (off, then on).',
// 吉祥物
'吉祥物':'Mascot','吉祥物位置和大小':'Mascot position & size','大小':'Size','左右位置':'Horizontal position','上下位置（正數往下）':'Vertical position (positive = down)',
'往下太多會壓到下面的文字，往上會被橘色標題列切掉；縮小一點就有更多空間可以移。':'Too far down covers the text below; too far up gets cut by the orange title bar. Shrink it a bit for more room.',
'花樣什麼時候換':'When to switch variants','按按鈕換頁時':'On button page change','隨機換花樣的機率':'Random variant chance',
'GIF':'GIF','吉祥物動作（換成自己的 GIF）':'Mascot animations (use your own GIFs)','📺 打開即時畫面':'📺 Open live view','點欄位選圖，或直接把 GIF 拖進去：螢幕會先':'Tap a slot to pick an image, or drop a GIF on it: the screen ','試播':'previews it first',
'，用 ◀ ▶ ▲ ▼ 調位置、－ ＋ 調大小，滿意按「儲存」才換上，按「取消」就回到原本的。轉檔在這個網頁裡做好再傳給顯示器，背景會自動去掉，頭上的特效（例如 zzz）會留著。每個動作最多 3 段：':'. Use ◀ ▶ ▲ ▼ to move it and － ＋ to resize; press "Save" to keep it or "Cancel" to go back. Conversion happens in this page before upload; the background is removed automatically and effects above the head (like zzz) are kept. Each action has up to 3 clips: the ',
'主動作':'Main','平常播，':' clip plays normally, ','花樣 2、3':'variants 2 and 3','偶爾出現。整個動作都空著就用小橘狐。':' show up now and then. If an action is empty, the little fox is used.',
'PNG / JPG 這種靜態圖：一張圖由左到右切成幾格':'Still images (PNG / JPG): split left-to-right into how many frames',
'待機':'Idle','沒在用 token 的時候':'when no tokens are being used','工作中':'Working','正在吃 token':'tokens are being used','緊張':'Worried','用量超過下面設定的 %':'usage is above the % set below','睡覺':'Sleeping','閒置太久或電腦沒開':'idle too long or PC is off','東張西望':'Looking around','倒地':'Knocked out','5 小時或每週用到 100%（第 3 頁除外）':'5-hour or weekly usage hit 100% (except page 3)',
'花樣 2':'Variant 2','花樣 3':'Variant 3','刪除':'Delete','往左':'Left','往右':'Right','往上':'Up','往下':'Down','縮小 10%':'Shrink 10%','放大 10%':'Grow 10%','儲存':'Save','取消':'Cancel','小橘狐':'Fox','（空）':'(empty)',
'顯示器的儲存空間沒有掛載成功，只能用小橘狐。':'The display\'s storage failed to mount, so only the fox is available.','看螢幕，調好按儲存':'Watch the screen, press Save when done','讀不到':'Can\'t read','讀不到吉祥物清單':'Can\'t read the mascot list','轉檔中…':'Converting…','傳到顯示器…':'Sending to the display…','上傳失敗':'Upload failed',
'這張看起來不太像像素圖，邊緣可能會糊一點':'This doesn\'t look like pixel art; edges may be a bit blurry','有些離角色太遠的特效被裁掉了':'Some effects far from the character were cropped','轉檔失敗':'Conversion failed','取消了，維持原本的':'Cancelled, kept the original','刪除失敗':'Delete failed',
'不是 GIF':'Not a GIF','GIF 裡沒有影格':'The GIF has no frames','找不到角色（整張都被當成背景了）':'No character found (the whole image was treated as background)','格式不對':'Wrong format','讀不到畫面（顯示器韌體要 v8 以上）':'Can\'t read the screen (display firmware v8+ needed)',
// 亮度、畫質、行為
'亮度':'Brightness','平常亮度':'Normal brightness','吉祥物睡著時':'While the mascot sleeps','睡著時設 0 就是關掉背光。':'0 while sleeping turns the backlight off.',
'畫質':'Picture','飽和度':'Saturation','對比':'Contrast','面板 Gamma 曲線':'Panel gamma curve','背景':'Background','純黑':'Pure black','深灰':'Dark gray',
'行為':'Behavior','總覽':'Overview','App 更新':'App update','檢查新版':'Check for updates','⬇️ 更新 App':'⬇️ Update App','查詢中…':'Checking…','檢查新的 exe…':'Checking the new exe…','換好了，重新開啟中…':'Done, restarting…','從 GitHub 下載新的 ClaudeMeter.exe（新版韌體也包在裡面），自己換掉再重開，設定和記錄都會留著。App 開著時每 12 小時會自己查一次。更新完再到下面「更新韌體」按一下，顯示器就是同一版。':'Downloads the new ClaudeMeter.exe from GitHub (the new firmware is bundled in it), swaps itself and restarts; settings and logs are kept. While running, the App checks every 12 hours. Afterwards press "Update firmware" below so the display matches.','要下載新版 App 並重新開啟嗎？大約 30～60 MB。':'Download the new App and restart? About 30–60 MB.','螢幕外觀':'Display','連線與更新':'Connection','畫面樣式':'Screen style','亮度和畫質':'Brightness & picture','情緒和睡覺':'Mood & sleep','用量到多少會緊張':'Get worried at usage','哪幾頁會緊張':'Pages that show worry','閒置多久休眠（吉祥物睡覺＋螢幕變暗）':'Sleep after idle (mascot sleeps + screen dims)','暗屏時按一下按鈕，亮多久':'Wake time after a button press while dim',
'螢幕暗著（吉祥物睡覺、電腦沒開也是）時，按一下只會把螢幕叫亮，不會換頁；亮著的時候再按才換頁。':'While the screen is dim (mascot asleep or PC off), a press only wakes it up without changing pages; press again while it\'s lit to change pages.',
'用量衝到 100% 時跳 GAME OVER':'Show GAME OVER when usage hits 100%','現在試一次':'Try it now','畫面方向':'Orientation','正常':'Normal','上下顛倒':'Upside down',
// WiFi
'在宿舍：把筆電的「行動熱點」打開，頻段選':'In a dorm: turn on your laptop\'s Mobile Hotspot, set the band to','（ESP32 只能連 2.4 GHz），再從下面選它。':' (ESP32 only supports 2.4 GHz), then pick it below.','掃描附近的 WiFi':'Scan for WiFi','WiFi 名稱':'WiFi name','WiFi 密碼':'WiFi password','儲存並連線':'Save & connect',
'掃描中…（約 3 秒）':'Scanning… (about 3 s)','強':'Strong','中':'Medium','弱':'Weak','沒找到，確認熱點有開、是 2.4 GHz':'Nothing found. Make sure the hotspot is on and 2.4 GHz.','掃描失敗，再試一次':'Scan failed, try again','先選或輸入 WiFi 名稱':'Pick or type a WiFi name first',
'已送出；如果這頁斷線，代表顯示器已經切到新的 WiFi 了。':'Sent. If this page disconnects, the display has switched to the new WiFi.','重新開機中…':'Rebooting…',
// OTA
'OTA':'OTA','韌體更新（不用插線）':'Firmware update (wireless)','選 GitHub Releases 下載的':'Choose the','（不是 _full.bin），或 App 編譯輸出在 firmware 資料夾的同名檔案。用 Arduino IDE 的話：':' from GitHub Releases (not _full.bin), or the file with the same name in the App\'s firmware folder. With Arduino IDE: ',
'草稿碼 → 匯出已編譯的二進位檔':'Sketch → Export Compiled Binary','，選 build 資料夾裡的':', then pick','。不要選 bootloader、partitions、merged、_full 那幾個。':' in the build folder. Don\'t pick the bootloader, partitions, merged or _full files.',
'目前的 Partition Scheme 沒有更新用的空間：先用 USB 燒一次，Tools → Partition Scheme 選「Default 4MB with spiffs」。':'The current Partition Scheme has no room for updates: flash once over USB with Tools → Partition Scheme → "Default 4MB with spiffs".','選擇 .bin 並更新':'Choose .bin & update',
'這個檔案不是 OTA 用的韌體：要選 claude_meter_vX.bin 或 claude_meter.ino.bin（_full.bin 請用 App 的「第一次燒錄」）':'This isn\'t an OTA firmware file: choose claude_meter_vX.bin or claude_meter.ino.bin (use the App\'s first-time flash for _full.bin)',
'目前的 Partition Scheme 不支援網頁更新，先用 USB 燒一次（Default 4MB with spiffs）':'The current Partition Scheme can\'t update from the web. Flash once over USB first (Default 4MB with spiffs)','（USB 比較慢，大約 2～3 分鐘）':' (USB is slower, about 2–3 min)',
'更新完成！顯示器正在重新開機，大約 10 秒後重新整理這頁。':'Done! The display is rebooting; this page reloads in about 10 s.','連線中斷：如果螢幕顯示 100% 並重新開機，代表其實已經更新好了。':'Connection lost. If the screen showed 100% and rebooted, the update actually finished.','上傳中…':'Uploading…',
// 開機
'開機':'Boot','開機預設連線方式':'Default connection at boot','USB 有線':'USB cable','開機選單會先停在這個選項，8 秒沒按按鈕就用它。':'The boot menu starts on this option and uses it if no button is pressed for 8 s.','重新開機':'Reboot','關閉':'Close','回到最上面':'Back to top',
// App 背景傳來的訊息
'尋找中…（插 USB 線，或同一個 WiFi）':'Searching… (plug in USB or join the same WiFi)','展示模式':'Demo mode','已過期（會自動續期；一直不行就按「登入 Claude」）':'Expired (renews automatically; if it keeps failing, press "Log in to Claude")','找不到登入資料（按「登入 Claude」）':'No login found (press "Log in to Claude")',
'準備中…':'Preparing…','查詢 GitHub 最新版…':'Checking GitHub for the latest version…','找到 ESP32，準備燒錄…':'Found the ESP32, getting ready…','清除整顆 flash 中（大約 10～20 秒）…':'Erasing the whole flash (about 10–20 s)…','改用慢速重試…':'Retrying at a slower speed…',
'燒錄完成！顯示器正在重新開機，之後可以直接用 OTA 更新。':'Flash complete! The display is rebooting; future updates can use OTA.','更新完成（OTA）！顯示器正在重新開機，大約 10 秒。':'Update complete (OTA)! The display is rebooting, about 10 s.',
'顯示器沒有連上：插上 USB 線，或讓顯示器跟電腦在同一個 WiFi':'Display not connected: plug in USB, or put the display and the PC on the same WiFi',
// 排行榜、第 6 頁電腦效能、錶盤主題、WiFi 訊號（v1.21 之後加的）
'排行榜':'Leaderboard','錶盤':'Dial','第 5 頁':'Page 5','第 6 頁':'Page 6','第 5 頁（排行榜）':'Page 5 (leaderboard)','第 6 頁（電腦效能）':'Page 6 (PC stats)',
'第 6 頁：電腦效能（CPU / RAM / GPU）':'Page 6: PC stats (CPU / RAM / GPU)','從 Claude Code 狀態列取得用量':'Get usage from the Claude Code status line','開著時 App 會在 Claude Code 加一個狀態列（顯示 5h / 7d 用量），Claude Code 在跑時用量即時更新、不會被限流。你已經有自己的狀態列就不會動它。只用 Claude App／網頁版時照舊問用量 API。':'When on, the App adds a status line to Claude Code (showing 5h / 7d usage). While Claude Code runs, usage updates live and never gets rate-limited. If you already have your own status line it is left alone. When you only use the Claude app / website, the usage API is still used.','即時（從 Claude Code 狀態列，不用問用量 API）':'Live (from the Claude Code status line, no usage API needed)','電腦效能':'PC stats','關閉':'Off',
'關掉就不送，顯示器按鈕會跳過這一頁。CPU 溫度想要更準：開著':'When off nothing is sent and the button skips this page. For a more accurate CPU temperature, run',
'，在選單打開 Options → Remote Web Server，App 會自動改用它的數字。':', turn on Options → Remote Web Server in its menu, and the App switches to its readings automatically.',
'排行榜（跟室友的顯示器連動）':'Leaderboard (linked with your roommates\' displays)','參加排行榜':'Join the leaderboard',
'暱稱（顯示器螢幕只顯示英文、數字）':'Nickname (the display only shows letters and digits)','例如 Willy':'e.g. Willy',
'群組密語（選填：密語一樣的人才看得到彼此）':'Group passphrase (optional: only people with the same one see each other)','例如 302寢':'e.g. Room302',
'跨網路（朋友不在同一個 WiFi 也能比）':'Across networks (compete with friends on other WiFi)','排名依據':'Rank by','5 小時用量':'5-hour usage','每週用量':'Weekly usage','今天的 token':'Tokens today',
'找不到室友？手動填他們電腦的 IP（逗號分開）':'Can\'t find your roommates? Enter their PCs\' IPs (comma-separated)',
'打開後，這台電腦每 5 秒在':'When on, every 5 s this PC broadcasts on the ','同一個網路':'same network',
'（同一個 WiFi、路由器或手機熱點）廣播一次：暱稱、5 小時 %、每週 %、今天的 token、是不是正在用。':' (same WiFi, router or phone hotspot): nickname, 5-hour %, weekly %, tokens today, and whether you\'re active. ',
'不會':'Never','送出專案名稱、對話內容或登入資料。每個人都要在自己的 App 打開，互相才看得到；':' sent: project names, conversations or login data. Everyone has to turn it on in their own App to see each other. ',
'跨網路':'Across networks',
'改成每 15 秒經過免費的公開中繼站（broker.emqx.io）交換，一定要設群組密語，內容用密語加密，中繼站只看得到亂碼，朋友填一樣的密語就會出現在同一張榜上；顯示器會多一頁「排行榜」，按按鈕就切得到。':' exchanges every 15 s through a free public relay (broker.emqx.io). It needs a group passphrase: data is encrypted with it so the relay only sees gibberish, and friends with the same passphrase share one board. The display gets an extra "Leaderboard" page you reach with the button.',
'第一次打開時 Windows 可能跳出防火牆視窗，請按「允許」（私人網路）。學校、宿舍的 WiFi 常常擋住裝置互連：廣播找不到人時，填上室友電腦的 IP 再試；還是不行就大家連同一支手機的熱點。':'The first time, Windows may ask about the firewall: click "Allow" (private networks). School and dorm WiFi often blocks devices from seeing each other: if the broadcast finds nobody, enter your roommates\' IPs; if that still fails, everyone joins the same phone hotspot.',
'還沒打開：在下面選「開」，室友也打開後就會出現在這裡':'Not on yet: choose "On" below. Roommates show up here once they turn it on too.',
'電腦端還沒打開排行榜（在 ClaudeMeter App 的「排行榜」打開）':'The PC hasn\'t turned on the leaderboard (turn it on under "Leaderboard" in the ClaudeMeter App)',
'你':'you','正在用':'Active','週':'wk','正在找同一個網路裡的其他顯示器…':'Looking for other displays on this network…',
'排行榜設定已儲存':'Leaderboard settings saved','存不起來':'Couldn\'t save','先取個暱稱':'Pick a nickname first',
'跨網路要先填群組密語（朋友填一樣的）':'Across networks needs a group passphrase first (friends use the same one)','跨網路要先設定群組密語（朋友填一樣的）':'Across networks needs a group passphrase (friends use the same one)',
'第 1 頁錶盤主題':'Page 1 dial theme','📊 經典':'📊 Classic','⏲️ 指針':'⏲️ Needle','⭕ 圓環':'⭕ Rings','👾 像素風':'👾 Pixel','📻 復古 VU':'📻 Retro VU','🔢 極簡大字':'🔢 Minimal',
'點下去螢幕會跳到第 1 頁，指針從 0 掃上來。指針和 VU 表有彈簧阻尼，用量變化時會甩一下再停住；圓環外圈是 5 小時、內圈是每週；像素風的 HP 血條是「還剩多少」。':'Picking one jumps the screen to page 1 and sweeps the needle up from 0. The needle and VU meter are spring-damped, so they overshoot a little when usage changes; the outer ring is 5-hour and the inner ring weekly; in Pixel the HP bar is how much is left.',
'WiFi 訊號':'WiFi signal','未連線':'Not connected','USB 模式（WiFi 關閉）':'USB mode (WiFi off)','自動重新連線中':'Reconnecting automatically',
'密碼可能錯了':'password may be wrong','找不到這個 WiFi':'WiFi not found','訊號斷掉':'signal lost','路由器把顯示器踢掉':'kicked off by the router','路由器拒絕連線':'router refused the connection',
'很好':'Great','普通':'OK','偏弱':'Weak-ish','很弱，靠近路由器一點':'Very weak, move closer to the router',
'被限流（可以按「立即更新用量」試一次）':'rate limited (you can try "Refresh usage now")','被限流，等一下':'rate limited, waiting',
};
const RX=[
[/^([a-z]+)・(.+)$/,(m,k,d)=>k+' · '+tr(d)],[/^(\d+) 分$/,'$1 min'],[/^(\d+) 秒$/,'$1 s'],[/^(\d+) 次$/,'$1×'],[/^離線（(\d+) 秒前）$/,'Offline ($1 s ago)'],[/^設定熱點 (.+)$/,'Setup hotspot $1'],
[/^5 小時 (\d+)%　每週 (\d+)%$/,'5-hour $1%  ·  weekly $2%'],[/^(?:(\d+) 天 )?(\d+) 小時 (\d+) 分$/,(m,d,h,n)=>(d?d+'d ':'')+h+'h '+n+'m'],[/^剩 (.+)（最低 (.+)）$/,'$1 free (lowest $2)'],
[/^(.+)（(\d+\.\d+\.\d+\.\d+)）$/,'$1 ($2)'],[/^(\d+) 格・(.+)・看螢幕，調好按儲存$/,'$1 frames · $2 · watch the screen, press Save when done'],[/^(\d+) 格・(.+)$/,'$1 frames · $2'],[/^試播中 ?(.*)$/,'Previewing $1'],
[/^顯示器的儲存空間：已用 (.+) \/ (.+)$/,'Display storage: $1 of $2 used'],[/^先把正在試播的 (\S+) 儲存或取消$/,'Save or cancel the $1 preview first'],[/^轉完還是太大（(.+)），換一張小一點或格數少一點的$/,'Still too big after converting ($1). Try a smaller image or fewer frames.'],
[/^螢幕正在試播 (\S+)，滿意就按「儲存」$/,'The screen is previewing $1. Press "Save" if you like it.'],[/^已換上 (\S+)$/,'Applied $1'],[/^螢幕播 (\S+) 6 秒，看(大小|位置)對不對$/,(m,a,b)=>'Playing '+a+' for 6 s. Check the '+(b==='大小'?'size':'position')+'.'],
[/^刪掉 (\S+)？$/,'Delete $1?'],[/^([\d.]+) 張\/秒$/,'$1 fps'],[/^已儲存，顯示器正在連「(.+)」。連上後設定熱點會關掉，之後用 (\S+) 打開這頁。$/,'Saved. The display is connecting to "$1". The setup hotspot turns off once it connects; after that open this page at $2.'],
[/^要用「(.+)」（(.+)）更新韌體嗎？更新時不要拔電。$/,'Update the firmware with "$1" ($2)? Don\'t unplug during the update.'],[/^上傳中 (\d+)%$/,'Uploading $1%'],[/^(?:傳送到顯示器|OTA 傳送中) (\d+)%(（USB.*）)?$/,(m,p,u)=>'Sending to the display '+p+'%'+(u?' (USB is slower, about 2–3 min)':'')],
[/^更新失敗：(.*)$/,'Update failed: $1'],[/^已經是最新版 (\S+)$/,'Up to date ($1)'],[/^目前 (\S+)$/,'Current $1'],[/^有新版 (\S+)（目前 (\S+)）(：現在是用原始碼執行，請下載新的原始碼)?$/,(m,a,b,c)=>'New version '+a+' (current '+b+')'+(c?': running from source, download the new source':'')],[/^有新版 App (\S+)$/,'New App version $1'],[/^下載中 (\d+)%$/,'Downloading $1%'],[/^(.+)（(.+)）([\d,]+) tok\/min$/,'$1 ($2) $3 tok/min'],[/^([\d,]+)（計算中…）$/,'$1 (counting…)'],
[/^USB (\S+)＋WiFi (\S+)$/,'USB $1 + WiFi $2'],[/^有效，到 (.+)$/,'Valid until $1'],
[/^(?:(\d+) 分 )?(\d+) 秒後(?:（(使用中|閒置)，每 (\d+) 秒）)?(　被限流，等一下)?$/,(m,mi,s,md,iv,b)=>'in '+(mi?mi+'m ':'')+s+'s'+(md?' ('+(md==='使用中'?'active':'idle')+', every '+iv+' s)':'')+(b?' · rate limited, waiting':'')],
[/^用這個 App 裡面附的韌體 (\S+)（跟 App 同一版）。$/,'Uses the firmware bundled in this App, $1 (same version as the App).'],[/^用這個 App 裡面附的韌體 (\S+)（App 是 (\S+)，版本不一樣：可以改用 GitHub 最新版）。$/,'Uses the firmware bundled in this App, $1 (the App is $2, so they differ; you can use the latest on GitHub instead).'],
[/^查詢 (.+) 中…$/,'Checking $1…'],[/^從 (\S+) 下載 (\S+)（(\S+)）。$/,'Downloads $2 ($3) from $1.'],[/^選了 (.+)（(.+)）。可以選 _full\.bin，或只有程式的 claude_meter_vX\.bin（會配上內附的 bootloader）。$/,'Selected $1 ($2). Either a _full.bin or an app-only claude_meter_vX.bin works (the bundled bootloader is added).'],
[/^自動（(.+)）$/,'Auto ($1)'],[/^，但是驅動程式沒裝好（裝置管理員錯誤代碼 (\S+)）。$/,', but its driver isn\'t installed (Device Manager error code $1).'],[/^① 按「下載驅動」安裝 (\S+) 驅動 ② 拔掉 USB 線再插回去 ③ 按「重新偵測」。$/,'① Press "Download driver" to install the $1 driver ② unplug and replug the USB cable ③ press "Rescan".'],
[/^用 OTA 更新（(WiFi|USB 線)，不用進燒錄模式）…$/,(m,h)=>'Updating over OTA ('+(h==='WiFi'?'WiFi':'USB cable')+', no boot mode needed)…'],[/^下載 (\S+) (.+)$/,'Downloading $1 $2'],[/^編譯 (\S+) 中…（第一次大約 2～4 分鐘，之後會快很多）$/,'Building $1… (about 2–4 min the first time, much faster after that)'],
[/^完成：(.+)$/,'Done: $1'],[/^顯示器已更新到 (\S+)，正在重新開機（約 10 秒）$/,'Display updated to $1, rebooting (about 10 s)'],[/^連接 (\S+)…（沒反應的話按住板子上的 BOOT 鍵）$/,'Connecting to $1… (if nothing happens, hold the BOOT button on the board)'],[/^連接 (\S+)…$/,'Connecting to $1…'],
[/^寫入中 (\d+)%（(.+)）$/,(m,p,w)=>'Writing '+p+'% ('+({'分割表':'partition table','程式':'app'}[w]||w)+')'],[/^GitHub 找不到 (\S+) 的韌體（(.+)）$/,'No firmware for $1 on GitHub ($2)'],[/^連不上 GitHub（(.+)）$/,'Can\'t reach GitHub ($1)'],
[/^今天 (\S+)$/,'today $1'],[/^共 (\d+) 台（只列出前幾名和你）。要改暱稱或關掉：在電腦的 ClaudeMeter App 裡設定。$/,'$1 displays (showing the top few and you). To change your nickname or turn it off, use the ClaudeMeter App on your PC.'],
[/^(?:共 (\d+) 台，)?顯示器螢幕上你的名字是$/,(m,n)=>(n?n+' displays. ':'')+'Your name on the display is'],[/^這台電腦的 IP：(.+)$/,(m,ips)=>'This PC\'s IP: '+ips.replace(/、/g,', ')],
[/^已連上 (.+)$/,'Connected via $1'],[/^連不上中繼站（(.+)）$/,'Can\'t reach the relay ($1)'],[/^UDP (\d+) 開不起來：(.*)$/,'Can\'t open UDP $1: $2'],[/^斷線（代碼 (\d+)）$/,'disconnected (code $1)'],
[/^已連 (.+)$/,(m,d)=>'connected '+tr(d)],[/^開機後斷線 (\d+) 次(?:（最後：(.+)）)?$/,(m,n,w)=>n+' drops since boot'+(w?' (last: '+tr(w)+')':'')],[/^目前數字是 (\d+) 分鐘前的$/,'numbers are $1 min old'],
];
const HAN=/[\u3400-\u9fff\uff08\uff09\u3000]/,root=document.documentElement,miss=new Set(),ATTR=['title','placeholder','data-n','aria-label'];
let lang=localStorage.getItem('cm_lang')||(/^zh/i.test(navigator.language||'')?'zh':'en');
function tr1(k){
  if(k in EN)return EN[k];
  if(!/[\u3400-\u9fff]/.test(k))return k.replace(/\uff08/g,' (').replace(/\uff09/g,')').replace(/\u3000/g,'  ');   // 只有全形括號、空白
  for(const [r,f] of RX)if(r.test(k))return k.replace(r,f);
  if(k.includes('\u3000'))return k.split('\u3000').map(x=>HAN.test(x)?tr(x):x).join('  ');   // 用全形空白隔開的幾段，各自翻
  if(k.includes('\n'))return k.split('\n').map(x=>HAN.test(x)?tr(x):x).join('\n');
  miss.add(k);return null}
function tr(s){const m=/^(\s*)([\s\S]*?)(\s*)$/.exec(s),v=tr1(m[2]);return v==null?s:m[1]+v+m[3]}
window.T=s=>lang==='en'&&HAN.test(s)?tr(s):s;            // 程式裡要自己翻的字串用 T('中文')
window.cmLang=()=>lang;
window.cmMissing=()=>[...miss];                            // 開發用：還沒翻到的中文
const rec=new WeakMap();                                   // 文字節點 → [中文, 英文]
const skip=n=>{const p=n.nodeType===3?n.parentNode:n;return !p||p.closest&&p.closest('script,style,#appLog,[data-noi18n]')};
function doText(n){
  const r=rec.get(n);
  if(lang==='en'){
    if(r&&n.data===r[1])return;
    if(!HAN.test(n.data)||skip(n))return;
    const e=tr(n.data);if(e!==n.data){rec.set(n,[n.data,e]);n.data=e}
  }else if(r&&n.data===r[1]){n.data=r[0];rec.delete(n)}
}
function doEl(el){
  if(skip(el))return;
  let r=rec.get(el);
  for(const a of ATTR){const v=el.getAttribute(a);if(v==null)continue;
    if(lang==='en'){if(r&&r[a]&&r[a][1]===v)continue;if(!HAN.test(v))continue;const e=tr(v);if(e!==v){if(!r)rec.set(el,r={});r[a]=[v,e];el.setAttribute(a,e)}}
    else if(r&&r[a]&&r[a][1]===v){el.setAttribute(a,r[a][0]);delete r[a]}}
}
function walk(node){
  if(node.nodeType===3){doText(node);return}
  if(node.nodeType!==1||skip(node))return;
  const w=document.createTreeWalker(node,5);let n=node;
  do{if(n.nodeType===3)doText(n);else doEl(n)}while((n=w.nextNode()))
}
const mo=new MutationObserver(ms=>{for(const m of ms){
  if(m.type==='characterData')doText(m.target);
  else if(m.type==='attributes')doEl(m.target);
  else m.addedNodes.forEach(walk)}});
// 確認視窗也翻
const c0=window.confirm.bind(window),a0=window.alert.bind(window);
window.confirm=m=>c0(T(String(m)));window.alert=m=>a0(T(String(m)));
function apply(){
  root.lang=lang==='en'?'en':'zh-Hant';
  const b=document.getElementById('lang');if(b){b.textContent=lang==='en'?'中文':'EN';b.title=lang==='en'?'切換成中文':'Switch to English'}
  walk(root);
  dispatchEvent(new Event('cm-lang'));                     // 讓設定頁重畫一次（數值單位、用量卡片）
}
document.addEventListener('DOMContentLoaded',()=>{
  apply();
  mo.observe(root,{subtree:true,childList:true,characterData:true,attributes:true,attributeFilter:ATTR});
  document.getElementById('lang').addEventListener('click',()=>{lang=lang==='en'?'zh':'en';localStorage.setItem('cm_lang',lang);apply()});
});
}
</script>
<script>
// ===== 吉祥物轉檔（在瀏覽器裡跑）：GIF/PNG → 偵測像素格子 → 去背 → 對齊本體 → CMS1 壓縮格式 =====
// 跟 pc/sprite2h.py 同一套做法，只是改成在網頁裡做，轉好直接上傳到 ESP32
const MAXF = 24, TRANS = 0xF81F;

// ---------- GIF 解碼（含透明、disposal、interlace） ----------
function lzw(min, data, n) {
  const out = new Uint8Array(n), prefix = new Int16Array(4096), suffix = new Uint8Array(4096), stk = new Uint8Array(4097);
  const clear = 1 << min, eoi = clear + 1;
  let size = min + 1, mask = (1 << size) - 1, next = eoi + 1, old = -1, first = 0, bits = 0, datum = 0, pi = 0, op = 0;
  for (let i = 0; i < clear; i++) { prefix[i] = -1; suffix[i] = i; }
  while (op < n) {
    while (bits < size) { if (pi >= data.length) return out; datum |= data[pi++] << bits; bits += 8; }
    let code = datum & mask; datum >>>= size; bits -= size;
    if (code === clear) { size = min + 1; mask = (1 << size) - 1; next = eoi + 1; old = -1; continue; }
    if (code === eoi) break;
    if (old === -1) { if (code >= clear) break; out[op++] = suffix[code]; old = first = code; continue; }
    const inCode = code; let sp = 0;
    if (code >= next) { stk[sp++] = first; code = old; }
    while (code >= clear) { if (sp >= 4096) return out; stk[sp++] = suffix[code]; code = prefix[code]; }
    first = suffix[code]; stk[sp++] = first;
    if (next < 4096) { prefix[next] = old; suffix[next] = first; next++; if ((next & mask) === 0 && next < 4096) { size++; mask = (1 << size) - 1; } }
    while (sp > 0 && op < n) out[op++] = stk[--sp];
    old = inCode;
  }
  return out;
}
function parseGIF(buf) {
  const d = new Uint8Array(buf); let p = 0;
  const u8 = () => d[p++], u16 = () => { const v = d[p] | d[p + 1] << 8; p += 2; return v; };
  const blocks = () => { const parts = []; let n = 0, s; while ((s = d[p++])) { parts.push(d.subarray(p, p + s)); p += s; n += s; } const o = new Uint8Array(n); let k = 0; for (const q of parts) { o.set(q, k); k += q.length; } return o; };
  if (String.fromCharCode(d[0], d[1], d[2]) !== 'GIF') throw new Error('不是 GIF');
  p = 6; const W = u16(), H = u16(), f = u8(); u8(); u8();
  let gct = null; if (f & 0x80) { const n = 2 << (f & 7); gct = d.subarray(p, p + 3 * n); p += 3 * n; }
  const cv = new Uint8ClampedArray(W * H * 4), frames = [], delays = [];
  let gce = { disp: 0, trans: -1, delay: 10 };
  while (p < d.length) {
    const b = u8();
    if (b === 0x3B) break;
    if (b === 0x21) { const lab = u8(), data = blocks(); if (lab === 0xF9 && data.length >= 4) gce = { disp: (data[0] >> 2) & 7, trans: data[0] & 1 ? data[3] : -1, delay: data[1] | data[2] << 8 }; continue; }
    if (b !== 0x2C) break;
    const ix = u16(), iy = u16(), iw = u16(), ih = u16(), pf = u8();
    let ct = gct; if (pf & 0x80) { const n = 2 << (pf & 7); ct = d.subarray(p, p + 3 * n); p += 3 * n; }
    const min = u8(), idx = lzw(min, blocks(), iw * ih);
    const save = gce.disp === 3 ? cv.slice() : null;
    const rows = [];
    if (pf & 0x40) { for (const [s, st] of [[0, 8], [4, 8], [2, 4], [1, 2]]) for (let y = s; y < ih; y += st) rows.push(y); }
    else for (let y = 0; y < ih; y++) rows.push(y);
    for (let r = 0; r < ih; r++) {
      const y = iy + rows[r]; if (y >= H) continue;
      for (let x = 0; x < iw; x++) {
        const c = idx[r * iw + x], X = ix + x; if (c === gce.trans || X >= W || !ct || c * 3 + 2 >= ct.length) continue;
        const o = (y * W + X) * 4; cv[o] = ct[c * 3]; cv[o + 1] = ct[c * 3 + 1]; cv[o + 2] = ct[c * 3 + 2]; cv[o + 3] = 255;
      }
    }
    frames.push({ data: cv.slice(), width: W, height: H });
    delays.push(gce.delay > 1 ? gce.delay * 10 : 100);
    if (gce.disp === 2) for (let y = iy; y < Math.min(H, iy + ih); y++) for (let x = ix; x < Math.min(W, ix + iw); x++) cv.fill(0, (y * W + x) * 4, (y * W + x) * 4 + 4);
    else if (save) cv.set(save);
    gce = { disp: 0, trans: -1, delay: 10 };
  }
  if (!frames.length) throw new Error('GIF 裡沒有影格');
  return { frames, delays };
}

// 透明的地方當成白底（之後會被去背），轉成 RGB float
function toRGB(img) {
  const n = img.width * img.height, a = new Float32Array(n * 3), s = img.data;
  for (let i = 0; i < n; i++) { const al = s[i * 4 + 3] / 255; for (let c = 0; c < 3; c++) a[i * 3 + c] = s[i * 4 + c] * al + 255 * (1 - al); }
  return { a, W: img.width, H: img.height };
}

// ---------- 偵測像素格子（pixgrid.detect） ----------
function score(pos, w, s) {
  let best = [0, 0], tot = 0; for (const v of w) tot += v;
  const tol = Math.max(1.5, s * 0.06), lim = Math.min(80, pos.length);
  for (let k = 0; k < lim; k++) {
    const o = pos[k]; let acc = 0;
    for (let i = 0; i < pos.length; i++) { let ph = (pos[i] - o) % s; if (ph < 0) ph += s; if (Math.min(ph, s - ph) <= tol) acc += w[i]; }
    const sc = acc / tot; if (sc > best[0]) best = [sc, ((o % s) + s) % s];
  }
  return best;
}
function edgesOf({ a, W, H }) {
  const res = {};
  for (const axis of [1, 0]) {
    const L = axis === 1 ? W : H, e = new Float64Array(Math.max(0, L - 1));
    for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) {
      if (axis === 1 && x < W - 1) { const i = (y * W + x) * 3, j = i + 3; e[x] += Math.abs(a[j] - a[i]) + Math.abs(a[j + 1] - a[i + 1]) + Math.abs(a[j + 2] - a[i + 2]); }
      if (axis === 0 && y < H - 1) { const i = (y * W + x) * 3, j = i + W * 3; e[y] += Math.abs(a[j] - a[i]) + Math.abs(a[j + 1] - a[i + 1]) + Math.abs(a[j + 2] - a[i + 2]); }
    }
    let mx = 0; for (const v of e) mx = Math.max(mx, v);
    const thr = mx * 0.25, P = [], Wt = [];
    for (let i = 0; i < e.length; i++) if (e[i] > thr) { P.push(i + 1); Wt.push(e[i]); }
    const kp = [], kw = [];
    for (let i = 0; i < P.length; i++) {
      if (i > 0 && P[i] - P[i - 1] <= 2 && Wt[i - 1] >= Wt[i]) continue;
      if (i + 1 < P.length && P[i + 1] - P[i] <= 2 && Wt[i + 1] > Wt[i]) continue;
      kp.push(P[i]); kw.push(Wt[i]);
    }
    res[axis] = [kp, kw];
  }
  return res;
}
// 已知格子大小 s：只算這一格的對齊位置（很快）
function offsetsAt(res, s) {
  return [res[1][0].length ? score(res[1][0], res[1][1], s)[1] : 0, res[0][0].length ? score(res[0][0], res[0][1], s)[1] : 0];
}
function detect(r, smin = 3) {
  const { W, H } = r, res = edgesOf(r);
  const cands = [];
  if (res[1][0].length && res[0][0].length)
    for (let s = smin; s < Math.min(W, H) / 6; s += 0.25) {
      const [sx, ox] = score(res[1][0], res[1][1], s), [sy, oy] = score(res[0][0], res[0][1], s);
      cands.push([(sx + sy) / 2, s, ox, oy]);
    }
  if (!cands.length) return [Math.max(1, Math.max(W, H) / 48), 0, 0, 0];
  const good = cands.filter(c => c[0] >= 0.85);
  const pick = good.length ? good.reduce((b, c) => c[1] > b[1] ? c : b) : cands.reduce((b, c) => c[0] > b[0] ? c : b);
  return [pick[1], pick[2], pick[3], pick[0]];
}
function median(v) { v.sort((x, y) => x - y); const n = v.length; return n % 2 ? v[n >> 1] : (v[n / 2 - 1] + v[n / 2]) / 2; }
function sample({ a, W, H }, s, ox, oy) {
  const x0 = ox - Math.floor(ox / s) * s, y0 = oy - Math.floor(oy / s) * s, xs = [], ys = [];
  for (let x = x0 + s / 2; x < W; x += s) xs.push(x);
  for (let y = y0 + s / 2; y < H; y += s) ys.push(y);
  const r = Math.max(1, Math.floor(s * 0.2)), gw = xs.length, gh = ys.length, out = new Uint8Array(gw * gh * 3);
  for (let j = 0; j < gh; j++) for (let i = 0; i < gw; i++) {
    const cy = Math.floor(ys[j]), cx = Math.floor(xs[i]), ch = [[], [], []];
    for (let y = Math.max(0, cy - r); y <= Math.min(H - 1, cy + r); y++)
      for (let x = Math.max(0, cx - r); x <= Math.min(W - 1, cx + r); x++)
        for (let c = 0; c < 3; c++) ch[c].push(a[(y * W + x) * 3 + c]);
    for (let c = 0; c < 3; c++) out[(j * gw + i) * 3 + c] = ch[c].length ? Math.floor(median(ch[c])) : 255;   // 跟 numpy 存進 uint8 一樣無條件捨去
  }
  return { g: out, gw, gh, xs, ys };
}
function paletteSnap(grids, maxc = 8, tol = 48) {
  const cnt = new Map();
  for (const { g } of grids) for (let i = 0; i < g.length; i += 3) { const k = (g[i] >> 2) << 12 | (g[i + 1] >> 2) << 6 | (g[i + 2] >> 2); cnt.set(k, (cnt.get(k) || 0) + 1); }
  const order = [...cnt.entries()].sort((x, y) => y[1] - x[1] || x[0] - y[0]), pal = [];
  for (const [k] of order) {
    const c = [((k >> 12) & 63) * 4 + 2, ((k >> 6) & 63) * 4 + 2, (k & 63) * 4 + 2];
    if (pal.every(q => Math.abs(c[0] - q[0]) + Math.abs(c[1] - q[1]) + Math.abs(c[2] - q[2]) > tol)) pal.push(c);
    if (pal.length >= maxc) break;
  }
  return grids.map(({ g }) => {
    const o = new Uint8Array(g.length);
    for (let i = 0; i < g.length; i += 3) {
      let bi = 0, bd = 1e9;
      for (let p = 0; p < pal.length; p++) { const dd = Math.abs(g[i] - pal[p][0]) + Math.abs(g[i + 1] - pal[p][1]) + Math.abs(g[i + 2] - pal[p][2]); if (dd < bd) { bd = dd; bi = p; } }
      o[i] = pal[bi][0]; o[i + 1] = pal[bi][1]; o[i + 2] = pal[bi][2];
    }
    return o;
  });
}
// 只去掉「從邊緣連過來的背景色」
function keepMask(sg, W, H, bg, tol) {
  const like = new Uint8Array(W * H), out = new Uint8Array(W * H);
  for (let i = 0; i < W * H; i++) like[i] = Math.abs(sg[i * 3] - bg[0]) + Math.abs(sg[i * 3 + 1] - bg[1]) + Math.abs(sg[i * 3 + 2] - bg[2]) <= tol;
  const st = [];
  for (let y = 0; y < H; y++) st.push(y * W, y * W + W - 1);
  for (let x = 0; x < W; x++) st.push(x, (H - 1) * W + x);
  while (st.length) {
    const i = st.pop(); if (!like[i] || out[i]) continue; out[i] = 1;
    const x = i % W, y = (i / W) | 0;
    if (x > 0) st.push(i - 1); if (x < W - 1) st.push(i + 1); if (y > 0) st.push(i - W); if (y < H - 1) st.push(i + W);
  }
  const m = new Uint8Array(W * H); for (let i = 0; i < W * H; i++) m[i] = out[i] ? 0 : 1; return m;
}
// 最大的一塊 = 角色本體（8 方向相連）
function largestPart(m, W, H) {
  const seen = new Uint8Array(W * H); let best = null;
  for (let i0 = 0; i0 < W * H; i0++) {
    if (!m[i0] || seen[i0]) continue;
    const comp = [], st = [i0]; seen[i0] = 1;
    while (st.length) {
      const i = st.pop(); comp.push(i); const x = i % W, y = (i / W) | 0;
      for (let dy = -1; dy <= 1; dy++) for (let dx = -1; dx <= 1; dx++) {
        const xx = x + dx, yy = y + dy, j = yy * W + xx;
        if (xx >= 0 && xx < W && yy >= 0 && yy < H && m[j] && !seen[j]) { seen[j] = 1; st.push(j); }
      }
    }
    if (!best || comp.length > best.length) best = comp;
  }
  return best || [];
}

const rgb565 = (r, g, b) => ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3);

// frames: [{data,width,height}]（RGBA），delays: 每格毫秒
function convert(frames, delays, opt = {}) {
  const tol = opt.tol ?? 40, colors = opt.colors ?? 8;
  // 太多格：平均挑 MAXF 格，被跳過的時間加到前一格，總長度不變
  let idx = frames.map((_, i) => i);
  if (frames.length > MAXF) idx = Array.from({ length: MAXF }, (_, i) => Math.round(i * (frames.length - 1) / (MAXF - 1)));
  const ms = idx.map((v, k) => { let t = 0; const end = k + 1 < idx.length ? idx[k + 1] : frames.length; for (let q = v; q < end; q++) t += delays[q] || 100; return Math.max(20, Math.min(t, 5000)); });
  const rgbs = idx.map(i => toRGB(frames[i]));
  // 格子大小：挑幾格來偵測取中位數（夠準，又不會太慢）
  const probe = rgbs.length <= 4 ? rgbs : [0, 1, 2, 3].map(k => rgbs[Math.round(k * (rgbs.length - 1) / 3)]);
  const dets = probe.map(r => detect(r));
  const s = median(dets.map(d => d[0]));
  const grids = rgbs.map(r => { const [ox, oy] = offsetsAt(edgesOf(r), s); return sample(r, s, ox, oy); });
  const snapped = paletteSnap(grids, Math.max(colors, 2));
  // 背景色：四周最常出現的顏色
  const bc = new Map();
  grids.forEach(({ gw, gh }, f) => { const g = snapped[f]; const add = i => { const k = g[i * 3] << 16 | g[i * 3 + 1] << 8 | g[i * 3 + 2]; bc.set(k, (bc.get(k) || 0) + 1); };
    for (let x = 0; x < gw; x++) { add(x); add((gh - 1) * gw + x); } for (let y = 0; y < gh; y++) { add(y * gw); add(y * gw + gw - 1); } });
  let bk = 0, bn = -1; for (const [k, n] of bc) if (n > bn || (n === bn && k < bk)) { bk = k; bn = n; }
  const bg = opt.noBg ? null : [bk >> 16 & 255, bk >> 8 & 255, bk & 255];
  const items = grids.map(({ gw, gh, ys }, f) => {
    const sg = snapped[f], m = bg ? keepMask(sg, gw, gh, bg, tol) : new Uint8Array(gw * gh).fill(1), body = largestPart(m, gw, gh);
    if (!body.length) return null;
    let x0 = 1e9, x1 = -1, y0 = 1e9, y1 = -1;
    for (const i of body) { const x = i % gw, y = (i / gw) | 0; x0 = Math.min(x0, x); x1 = Math.max(x1, x); y0 = Math.min(y0, y); y1 = Math.max(y1, y); }
    return { sg, m, gw, gh, bw: x1 - x0 + 1, bh: y1 - y0 + 1, cx: (x0 + x1 + 1) >> 1, bottom: y1 + 1, bottomPx: ys[y1] + s / 2 };
  });
  const valid = items.filter(Boolean);
  if (!valid.length) throw new Error('找不到角色（整張都被當成背景了）');
  const base = Math.max(...valid.map(it => it.bottomPx));
  for (const it of valid) it.dy = Math.round((it.bottomPx - base) / s);
  let bw = Math.max(...valid.map(it => it.bw)), bh = Math.max(...valid.map(it => it.bh));
  const k = Math.max(1, Math.ceil(Math.max(bw, bh) / 48));          // 本體太大：每 k 格取 1 格
  const pts = items.map(it => {
    const P = []; if (!it) return P;
    for (let j = 0; j < it.gh; j++) for (let i = 0; i < it.gw; i++) {
      if (!it.m[j * it.gw + i]) continue;
      const dx = i - it.cx, dy = j - it.bottom + it.dy;
      if (dx % k || dy % k) continue;
      const q = (j * it.gw + i) * 3;
      P.push([dx / k, dy / k, rgb565(it.sg[q], it.sg[q + 1], it.sg[q + 2])]);
    }
    return P;
  });
  bw = Math.ceil(bw / k); bh = Math.ceil(bh / k);
  // 畫布：包住所有格子的所有像素（本體＋特效），太遠的特效裁掉
  let mnx = 0, mxx = 0, mny = 0, mxy = 0, clipped = 0;
  const LX = 48, UY = 80, DY = 16;
  for (const P of pts) for (const [dx, dy] of P) { if (dx < -LX || dx >= LX || dy < -UY || dy >= DY) continue; mnx = Math.min(mnx, dx); mxx = Math.max(mxx, dx + 1); mny = Math.min(mny, dy); mxy = Math.max(mxy, dy + 1); }
  const w = mxx - mnx, h = mxy - mny, ax = -mnx, ay = -mny;
  const out = pts.map(P => { const f = new Uint16Array(w * h).fill(TRANS); for (const [dx, dy, c] of P) { const X = dx + ax, Y = dy + ay; if (X >= 0 && X < w && Y >= 0 && Y < h) f[Y * w + X] = c === TRANS ? 0xF81E : c; else clipped++; } return f; });
  return { w, h, ax, ay, bw, bh, ms, frames: out, gridPx: s, down: k, clipped, score: median(dets.map(d => d[3])) };
}

// QR code 產生器（byte 模式、錯誤修正 M、版本 1～6，網址夠用）
function qrMatrix(text){
  const data=[...new TextEncoder().encode(text)];
  const V=[[26,10,1],[44,16,1],[70,26,1],[100,18,2],[134,24,2],[172,16,4]];   // 總碼字、每塊 EC、塊數
  let ver=0;while(ver<6&&(V[ver][0]-V[ver][1]*V[ver][2])<data.length+2)ver++;
  if(ver>=6)return null;
  const [tot,ecn,nb]=V[ver],dn=tot-ecn*nb,n=17+4*(ver+1);
  const bits=[],put=(v,l)=>{for(let i=l-1;i>=0;i--)bits.push(v>>i&1)};
  put(4,4);put(data.length,8);data.forEach(b=>put(b,8));put(0,Math.min(4,dn*8-bits.length));
  while(bits.length%8)bits.push(0);
  const cw=[];for(let i=0;i<bits.length;i+=8)cw.push(parseInt(bits.slice(i,i+8).join(''),2));
  for(let p=0;cw.length<dn;p^=1)cw.push(p?0x11:0xEC);
  const mul=(x,y)=>{let z=0;for(let i=7;i>=0;i--){z=(z<<1)^((z>>7)*0x11D);z^=(y>>i&1)*x}return z};
  const div=[];for(let i=0;i<ecn-1;i++)div.push(0);div.push(1);
  for(let i=0,r=1;i<ecn;i++){for(let j=0;j<ecn;j++){div[j]=mul(div[j],r);if(j+1<ecn)div[j]^=div[j+1]}r=mul(r,2)}
  const bl=dn/nb,blocks=[],ecs=[];
  for(let b=0;b<nb;b++){const d=cw.slice(b*bl,b*bl+bl),r=new Array(ecn).fill(0);
    for(const x of d){const f=x^r.shift();r.push(0);div.forEach((c,i)=>r[i]^=mul(c,f))}
    blocks.push(d);ecs.push(r)}
  const all=[];for(let i=0;i<bl;i++)blocks.forEach(d=>all.push(d[i]));for(let i=0;i<ecn;i++)ecs.forEach(e=>all.push(e[i]));
  const M=[],F=[];for(let y=0;y<n;y++){M.push(new Array(n).fill(0));F.push(new Array(n).fill(0))}
  const fn=(x,y,d)=>{M[y][x]=d?1:0;F[y][x]=1};
  for(let i=0;i<n;i++){fn(6,i,i%2==0);fn(i,6,i%2==0)}
  for(const [cx,cy] of [[3,3],[n-4,3],[3,n-4]])for(let dy=-4;dy<=4;dy++)for(let dx=-4;dx<=4;dx++){const x=cx+dx,y=cy+dy,d=Math.max(Math.abs(dx),Math.abs(dy));if(x>=0&&x<n&&y>=0&&y<n)fn(x,y,d!=2&&d!=4)}
  if(ver>0){const a=n-7;for(let dy=-2;dy<=2;dy++)for(let dx=-2;dx<=2;dx++)fn(a+dx,a+dy,Math.max(Math.abs(dx),Math.abs(dy))!=1)}
  const fmt=mask=>{let r=mask;for(let i=0;i<10;i++)r=(r<<1)^((r>>9)*0x537);const b=((mask<<10)|r)^0x5412,g=i=>b>>i&1;   // M 等級 = 00
    for(let i=0;i<=5;i++)fn(8,i,g(i));fn(8,7,g(6));fn(8,8,g(7));fn(7,8,g(8));for(let i=9;i<15;i++)fn(14-i,8,g(i));
    for(let i=0;i<8;i++)fn(n-1-i,8,g(i));for(let i=8;i<15;i++)fn(8,n-15+i,g(i));fn(8,n-8,1)};
  fmt(0);
  let k=0;
  for(let r=n-1;r>=1;r-=2){if(r==6)r=5;
    for(let v=0;v<n;v++)for(let j=0;j<2;j++){const x=r-j,y=((r+1)&2)==0?n-1-v:v;
      if(!F[y][x]&&k<all.length*8){M[y][x]=all[k>>3]>>(7-(k&7))&1;k++}}}
  const MK=[(x,y)=>(x+y)%2==0,(x,y)=>y%2==0,(x,y)=>x%3==0,(x,y)=>(x+y)%3==0,(x,y)=>(Math.floor(x/3)+Math.floor(y/2))%2==0,(x,y)=>x*y%2+x*y%3==0,(x,y)=>(x*y%2+x*y%3)%2==0,(x,y)=>((x+y)%2+x*y%3)%2==0];
  const flip=m=>{for(let y=0;y<n;y++)for(let x=0;x<n;x++)if(!F[y][x]&&MK[m](x,y))M[y][x]^=1};
  const pen=()=>{let p=0,dk=0;                                     // 簡化版扣分：連續同色、2×2 方塊、黑白比例
    for(let y=0;y<n;y++)for(let x=0;x<n;x++){dk+=M[y][x];
      if(x<n-1&&y<n-1&&M[y][x]==M[y][x+1]&&M[y][x]==M[y+1][x]&&M[y][x]==M[y+1][x+1])p+=3}
    for(let a=0;a<2;a++)for(let i=0;i<n;i++){let run=1;for(let j=1;j<n;j++){const c=a?M[j][i]:M[i][j],q=a?M[j-1][i]:M[i][j-1];if(c==q){run++;if(run==5)p+=3;else if(run>5)p++}else run=1}}
    return p+Math.floor(Math.abs(dk*20-n*n*10)/(n*n))*10};
  let best=0,bp=1e9;
  for(let m=0;m<8;m++){flip(m);fmt(m);const p=pen();if(p<bp){bp=p;best=m}flip(m)}
  flip(best);fmt(best);
  return M;
}

// ---------- CMS1 壓縮格式（RLE） ----------
function encodeCMS(c) {
  const F = c.frames.length, hdr = 12 + 2 * F + 4 * F, data = [], offs = [];
  for (const f of c.frames) {
    offs.push(data.length);
    let i = 0;
    while (i < f.length) {
      let n = 1;
      if (f[i] === TRANS) { while (i + n < f.length && f[i + n] === TRANS && n < 128) n++; data.push(0x80 | (n - 1)); }
      else { while (i + n < f.length && f[i + n] === f[i] && n < 128) n++; data.push(n - 1, f[i] & 255, f[i] >> 8); }
      i += n;
    }
  }
  const b = new Uint8Array(hdr + data.length), dv = new DataView(b.buffer);
  b.set([67, 77, 83, 49, c.w, c.h, F, 1, c.ax, c.ay, c.bw, c.bh]);
  c.ms.forEach((m, k) => dv.setUint16(12 + 2 * k, m, true));
  offs.forEach((o, k) => dv.setUint32(12 + 2 * F + 4 * k, o, true));
  b.set(data, hdr);
  return b;
}
function decodeCMS(buf) {
  const b = new Uint8Array(buf), dv = new DataView(b.buffer, b.byteOffset, b.byteLength);
  if (b.length < 12 || b[0] !== 67 || b[1] !== 77 || b[2] !== 83 || b[3] !== 49) throw new Error('格式不對');
  const w = b[4], h = b[5], F = b[6], ax = b[8], ay = b[9], bw = b[10], bh = b[11], hdr = 12 + 6 * F, ms = [], frames = [];
  for (let k = 0; k < F; k++) ms.push(dv.getUint16(12 + 2 * k, true));
  for (let k = 0; k < F; k++) {
    let p = hdr + dv.getUint32(12 + 2 * F + 4 * k, true), i = 0; const f = new Uint16Array(w * h);
    while (i < w * h && p < b.length) { const t = b[p++]; if (t & 0x80) { const n = (t & 127) + 1; f.fill(TRANS, i, i + n); i += n; } else { const n = t + 1, c = b[p] | b[p + 1] << 8; p += 2; f.fill(c, i, i + n); i += n; } }
    frames.push(f);
  }
  return { w, h, ax, ay, bw, bh, ms, frames };
}

{
const $=s=>document.querySelector(s),$$=s=>[...document.querySelectorAll(s)];
let st={},timers={},busy=0;
const toast=t=>{const e=$('#toast');e.textContent=t;e.style.opacity=1;clearTimeout(e.t);e.t=setTimeout(()=>e.style.opacity=0,2200)};
const unit={bri:'%',sbr:'%',sat:'%',con:'%',zoom:'%',vch:'%',wpct:'%',slp:' 分',cx:'',oy:' px',tms:' ms',wake:' 秒'};
async function api(path,opt){const r=await fetch(path,opt);return r.json()}
function set(k,v){clearTimeout(timers[k]);busy++;timers[k]=setTimeout(async()=>{try{render(await api('/api/set?'+k+'='+v,{method:'POST'}))}catch(e){toast('連不上顯示器')}busy--},120)}
const esc=t=>String(t).replace(/[&<>"']/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c]));
const kb=n=>(n/1024).toFixed(n<10240?1:0)+' KB';
const big=n=>n>=1e9?(n/1e9).toFixed(2)+'B':n>=1e6?(n/1e6).toFixed(2)+'M':n>=1e3?(n/1e3).toFixed(1)+'k':String(n);
const dur=t=>{const d=Math.floor(t/86400),h=Math.floor(t/3600)%24,m=Math.floor(t/60)%60;return (d?d+' 天 ':'')+h+' 小時 '+m+' 分'};
function sig(s){if(s.mode!==1)return 'USB 模式（WiFi 關閉）';const why={2:'密碼可能錯了',15:'密碼可能錯了',202:'密碼可能錯了',204:'密碼可能錯了',201:'找不到這個 WiFi',200:'訊號斷掉',4:'訊號斷掉',3:'路由器把顯示器踢掉',203:'路由器拒絕連線'}[s.wwhy]||(s.wwhy?'斷線（代碼 '+s.wwhy+'）':'');
  const dr=s.wdrop?'　開機後斷線 '+s.wdrop+' 次'+(why?'（最後：'+why+'）':''):'';
  if(!s.wifi)return '<b style="color:#e5484d">自動重新連線中</b>'+(why?'　'+why:'')+(s.wdrop?'　開機後斷線 '+s.wdrop+' 次':'');
  const r=s.rssi||0,n=r>=-60?3:r>=-70?2:r>=-80?1:0,w=['很弱，靠近路由器一點','偏弱','普通','很好'][n];
  let bars='<em class="sig">';for(let i=0;i<3;i++)bars+='<i class="'+(i<n?'on':'')+'" style="height:'+(5+i*4)+'px"></i>';bars+='</em>';
  return '<em class="sgw">'+bars+' '+r+' dBm　'+w+'</em>'+(s.wup?'　已連 '+dur(s.wup):'')+dr}
function render(s){
  if(s!==st)useAt=Date.now();st=s;useTick();
  $$('input[type=range]').forEach(r=>{const k=r.dataset.k;if(!(k in s))return;if(document.activeElement!==r)r.value=s[k];$('#v_'+k).textContent=(k==='oy'&&s[k]>0?'+':'')+s[k]+T(unit[k])});
  $$('[data-seg]').forEach(g=>g.querySelectorAll('button[data-v]').forEach(b=>b.classList.toggle('on',String(s[g.dataset.seg])===b.dataset.v)));
  $$('[data-wp]').forEach(c=>c.checked=!!(s.wpg>>c.dataset.wp&1));
  $$('[data-pg]').forEach(b=>b.classList.toggle('on',+b.dataset.pg===s.page));
  const pgm=s.pgm!=null?s.pgm:(s.np>4?31:15);              // 哪幾頁有出現（舊韌體沒有 pgm）
  $('#pg5').style.display=pgm>>4&1?'':'none';$('#pg6').style.display=pgm>>5&1?'':'none';
  $('#vchBox').style.display=s.vsw?'none':'';
  $('#otaWarn').style.display=s.ota?'none':'';
  const pc=s.pc?'已連線':(s.age?'離線（'+s.age+' 秒前）':'還沒連過');
  $('#stat').innerHTML=['WiFi',s.wifi?esc(s.ssid)+'（'+s.ip+'）':(s.ap?'設定熱點 '+esc(s.apName):'未連線'),'WiFi 訊號',sig(s),'電腦',pc,
    '用量',s.ok?'5 小時 '+s.u5.toFixed(0)+'%　每週 '+s.uw.toFixed(0)+'%':'—','正在吃',s.proj?esc(s.proj):'沒有',
    '累計 token',s.lt?big(s.lt):'—（電腦端還沒送）','GAME OVER',(s.goc||0)+' 次',
    '運行時間',dur(s.up||0),'畫面',s.fps+' fps','記憶體','剩 '+kb(s.heap)+'（最低 '+kb(s.mheap||0)+'）','韌體',esc(s.ver||'')+'　'+esc(s.fw)].map(t=>'<span>'+t+'</span>').join('');
}
$$('input[type=range]').forEach(r=>r.addEventListener('input',()=>{const k=r.dataset.k;$('#v_'+k).textContent=(k==='oy'&&r.value>0?'+':'')+r.value+T(unit[k]);set(k,r.value)}));
$$('[data-seg]').forEach(g=>g.addEventListener('click',e=>{const b=e.target.closest('button[data-v]');if(b)set(g.dataset.seg,b.dataset.v)}));
$$('[data-wp]').forEach(c=>c.addEventListener('change',()=>{let m=0;$$('[data-wp]').forEach(x=>{if(x.checked)m|=1<<x.dataset.wp});set('wpg',m)}));
$$('[data-pg]').forEach(b=>b.addEventListener('click',()=>set('page',b.dataset.pg)));
// ---------- 用量大卡片（手機打開最先看到的）：圓環＋幾點重設倒數 ----------
let useAt=0;
const EN_=()=>window.cmLang&&cmLang()==='en';
const two=n=>String(n).padStart(2,'0');
const left5=t=>{const h=Math.floor(t/3600),m=Math.floor(t/60)%60;return EN_()?'resets in '+h+':'+two(m)+':'+two(t%60):h+':'+two(m)+':'+two(t%60)+' 後重設'};
const leftW=t=>{const d=Math.floor(t/86400),h=Math.floor(t/3600)%24,m=Math.floor(t/60)%60;
  return EN_()?'resets in '+(d?d+'d '+h+'h':h+'h '+m+'m'):(d?d+' 天 '+h+' 小時':h+' 小時 '+m+' 分')+'後重設'};
function gauge(id,v,left,fmt){
  const g=$(id),ok=!!st.ok&&typeof v==='number',p=ok?Math.max(0,Math.min(100,v)):0;
  g.className='gauge lv'+(!ok?'x':p>=100?2:p>=(st.wpct||80)?1:0);
  g.querySelector('.ar').style.strokeDashoffset=(301.6*(1-p/100)).toFixed(1);
  g.querySelector('b').innerHTML=ok?Math.round(v)+'<small>%</small>':'--';
  g.querySelector('.gr').textContent=!ok?(EN_()?'no usage data yet':'還沒拿到用量'):left>0?fmt(left):'—';
}
function useTick(){
  if(!('u5' in st))return;
  const e=Math.floor((Date.now()-useAt)/1000);
  gauge('#g5',st.u5,st.l5?st.l5-e:0,left5);gauge('#gw',st.uw,st.lw?st.lw-e:0,leftW);
  const en=EN_(),m=[];
  if(st.proj)m.push((en?'Working on ':'正在用 ')+'<b>'+esc(st.proj)+'</b>');
  m.push((en?'PC ':'電腦 ')+'<b>'+(st.pc?(en?'online':'已連線'):(en?'offline':'離線'))+'</b>');
  if(st.wifi)m.push('WiFi <b>'+esc(st.ssid)+'</b>');
  $('#useMeta').innerHTML=m.map(x=>'<span>'+x+'</span>').join('');
  if($('#qrBox').style.display!=='none')drawQR();
}
setInterval(useTick,1000);
addEventListener('cm-lang',()=>{if('u5' in st)render(st);if($('#qrBox').style.display!=='none')drawQR()});
// 手機打開這頁：同一個 WiFi 掃 QR code 就好（顯示器在設定熱點模式時是 192.168.4.1）
const phoneURL=()=>st.wifi&&st.ip&&st.ip!=='0.0.0.0'?'http://'+st.ip+'/':st.ap?'http://192.168.4.1/':'';
let qrFor='';
function drawQR(){
  const u=phoneURL(),en=EN_();
  $('#qrUrl').textContent=u||(en?'The display isn\'t on WiFi yet':'顯示器還沒連上 WiFi');
  $('#qrNote').textContent=!u?(en?'Set up WiFi in the WiFi section below first.':'先在下面的 WiFi 區塊設定好。'):st.wifi?
    (en?'Put your phone on the same WiFi ('+st.ssid+'), then scan with the camera. You can also type http://claude-meter.local (some Android phones don\'t support .local; use the IP above).':'手機連同一個 WiFi（'+st.ssid+'），用相機掃一下就能看用量、改設定。也可以打 http://claude-meter.local（部分 Android 不支援 .local，就用上面的 IP）。'):
    (en?'Connect your phone to the "'+st.apName+'" hotspot first, then scan.':'手機先連到「'+st.apName+'」熱點再掃。');
  const cv=$('#qr');if(!u){cv.style.display='none';return}cv.style.display='';
  if(qrFor===u)return;qrFor=u;
  const M=qrMatrix(u),n=M.length,q=3,s=4,W=(n+2*q)*s,x=cv.getContext('2d');
  cv.width=cv.height=W;x.fillStyle='#fff';x.fillRect(0,0,W,W);x.fillStyle='#000';
  for(let y=0;y<n;y++)for(let i=0;i<n;i++)if(M[y][i])x.fillRect((i+q)*s,(y+q)*s,s,s);
}
$('#qrBtn').addEventListener('click',()=>{const b=$('#qrBox'),on=b.style.display==='none';b.style.display=on?'':'none';if(on)drawQR()});
if(matchMedia('(pointer:coarse)').matches){$('#qrRow').style.display='none';if(!matchMedia('(display-mode: standalone)').matches&&!navigator.standalone)$('#homeTip').style.display=''}
$('#goTest').addEventListener('click',async()=>{try{await api('/api/gameover',{method:'POST'});toast('看螢幕！')}catch(e){toast('連不上顯示器')}});

// ---------- 吉祥物動作欄位 ----------
const STATES=[['idle','待機','沒在用 token 的時候'],['work','工作中','正在吃 token'],['worry','緊張','用量超過下面設定的 %'],['sleep','睡覺','閒置太久或電腦沒開'],['look','東張西望','第 3 頁'],['down','倒地','5 小時或每週用到 100%（第 3 頁除外）']];
const SLOTN=['主動作','花樣 2','花樣 3'];
const anims={};   // 欄位名稱 → {clip, bmp[], f, t}
let html='';
for(const [k,n,d] of STATES){
  html+='<h3>'+n+' <span class="note">'+k+'・'+d+'</span></h3><div class="slots">';
  for(let v=1;v<=3;v++){const id=k+'_'+v;html+='<div class="slot" data-slot="'+id+'"><button class="x" title="刪除">✕</button><canvas width="84" height="84"></canvas><div class="t">'+SLOTN[v-1]+'</div><div class="i"></div><div class="pos"></div><div class="nudge"><button data-d="x-" title="往左">◀</button><button data-d="x+" title="往右">▶</button><button data-d="y-" title="往上">▲</button><button data-d="y+" title="往下">▼</button><button data-d="z-" title="縮小 10%">－</button><button data-d="z+" title="放大 10%">＋</button></div><div class="tbar"><button class="ok" type="button">儲存</button><button class="no" type="button">取消</button></div><input type="file" accept="image/gif,image/png,image/jpeg,image/webp" style="display:none"></div>'}
  html+='</div>';
}
$('#slotBox').innerHTML=html;
function frameBitmaps(c){
  return c.frames.map(f=>{const cv=document.createElement('canvas');cv.width=c.w;cv.height=c.h;const x=cv.getContext('2d'),im=x.createImageData(c.w,c.h);
    for(let i=0;i<f.length;i++){const v=f[i];if(v===0xF81F)continue;im.data[i*4]=(v>>11)*255/31;im.data[i*4+1]=(v>>5&63)*255/63;im.data[i*4+2]=(v&31)*255/31;im.data[i*4+3]=255}
    x.putImageData(im,0,0);return cv});
}
function setAnim(id,clip){if(!clip){delete anims[id];return}anims[id]={clip,bmp:frameBitmaps(clip),f:0,t:performance.now()}}
const pos={};
let trial=null;      // 試播中：{id, x, y, z}
const curPos=id=>trial&&trial.id===id?trial:(pos[id]||(pos[id]={x:0,y:0,z:100}));
function showPos(id){const p=curPos(id),e=$('[data-slot="'+id+'"] .pos'),t=[];
  if(p.x)t.push((p.x>0?'→':'←')+Math.abs(p.x));if(p.y)t.push((p.y>0?'↓':'↑')+Math.abs(p.y));if((p.z||100)!==100)t.push((p.z||100)+'%');
  e.textContent=(trial&&trial.id===id?'試播中 ':'')+t.join(' ')}
function markTrial(){for(const el of $$('.slot')){el.classList.toggle('trial',!!trial&&trial.id===el.dataset.slot);showPos(el.dataset.slot)}}
function slotInfo(id,txt,cls){const e=$('[data-slot="'+id+'"] .i');e.textContent=txt;e.className='i'+(cls?' '+cls:'')}
function tick(now){
  for(const el of $$('.slot')){
    const id=el.dataset.slot,a=anims[id],cv=el.querySelector('canvas'),x=cv.getContext('2d');
    x.imageSmoothingEnabled=false;x.fillStyle='#0b0d10';x.fillRect(0,0,84,84);
    el.classList.toggle('has',!!a);
    if(!a){const base=id.slice(0,-2),any=[1,2,3].some(v=>anims[base+'_'+v]);x.fillStyle='#3a434f';x.font='12px sans-serif';x.textAlign='center';x.fillText(id.endsWith('_1')&&!any?'小橘狐':'（空）',42,46);continue}
    const c=a.clip;let d=c.ms[a.f]||200;
    while(now-a.t>=d){a.t+=d;a.f=(a.f+1)%c.frames.length;d=c.ms[a.f]||200;if(now-a.t>5000)a.t=now}
    const sc=Math.max(1,Math.floor(Math.min(80/c.w,80/c.h))),w=c.w*sc,h=c.h*sc;
    x.drawImage(a.bmp[a.f],(84-w)>>1,(84-h)>>1,w,h);
  }
  requestAnimationFrame(tick);
}
requestAnimationFrame(tick);
async function loadClips(){
  try{
    const r=await api('/api/clips');
    if(r.trial&&(!trial||trial.id!==r.trial.slot)){             // 重新整理網頁前就在試播
      trial={id:r.trial.slot,x:r.trial.x,y:r.trial.y,z:r.trial.z};
      try{setAnim(trial.id,decodeCMS(await (await fetch('/m/trial.cms',{cache:'no-store'})).arrayBuffer()));anims[trial.id].bytes=-1}catch(e){}
    }else if(!r.trial&&trial)trial=null;
    markTrial();
    $('#fsInfo').textContent=r.fs?'顯示器的儲存空間：已用 '+kb(r.fsu)+' / '+kb(r.fst):'顯示器的儲存空間沒有掛載成功，只能用小橘狐。';
    for(const el of $$('.slot')){const id=el.dataset.slot,info=r.slots[id];
      pos[id]=info?{x:info.x||0,y:info.y||0,z:info.z||100}:{x:0,y:0,z:100};showPos(id);
      if(trial&&trial.id===id){slotInfo(id,'看螢幕，調好按儲存');continue}
      if(!info){setAnim(id,null);slotInfo(id,'');continue}
      if(anims[id]&&anims[id].bytes===info.b)continue;
      try{const buf=await (await fetch('/m/'+id+'.cms',{cache:'no-store'})).arrayBuffer();setAnim(id,decodeCMS(buf));anims[id].bytes=info.b;slotInfo(id,info.n+' 格・'+kb(info.b))}
      catch(e){slotInfo(id,'讀不到','err')}}
  }catch(e){$('#fsInfo').textContent='讀不到吉祥物清單'}
}
async function readImage(file){
  const head=new Uint8Array(await file.slice(0,6).arrayBuffer());
  if(String.fromCharCode(...head.slice(0,3))==='GIF'){const g=parseGIF(await file.arrayBuffer());return g}
  const bmp=await createImageBitmap(file),n=+$('#strip').value,fw=Math.floor(bmp.width/n),frames=[];
  for(let i=0;i<n;i++){const cv=document.createElement('canvas');cv.width=fw;cv.height=bmp.height;const x=cv.getContext('2d');x.drawImage(bmp,-i*fw,0);frames.push(x.getImageData(0,0,fw,bmp.height))}
  return {frames,delays:frames.map(()=>0)};
}
async function useFile(id,file){
  if(!file)return;
  if(trial&&trial.id!==id){toast('先把正在試播的 '+trial.id+' 儲存或取消');return}
  slotInfo(id,'轉檔中…');busy++;
  await new Promise(r=>setTimeout(r,30));
  try{
    const g=await readImage(file);
    const c=convert(g.frames,g.delays);
    if(g.delays.every(d=>!d))c.ms=c.ms.map(()=>0);          // 靜態圖：用顯示器預設的速度
    const bytes=encodeCMS(c);
    if(bytes.length>96*1024)throw new Error('轉完還是太大（'+kb(bytes.length)+'），換一張小一點或格數少一點的');
    setAnim(id,c);slotInfo(id,'傳到顯示器…');
    const fd=new FormData();fd.append('f',new Blob([bytes]),id+'.cms');
    const r=await fetch('/api/clip?trial=1',{method:'POST',body:fd}),j=await r.json();
    if(!r.ok||j.ok===0)throw new Error(j.err||'上傳失敗');
    anims[id].bytes=-1;
    trial={id,x:0,y:0,z:100};markTrial();
    slotInfo(id,c.frames.length+' 格・'+kb(bytes.length)+'・看螢幕，調好按儲存',c.score<0.6?'warn':'');
    openMirror();
    if(c.score<0.6)toast('這張看起來不太像像素圖，邊緣可能會糊一點');else toast('螢幕正在試播 '+id+'，滿意就按「儲存」');
    if(c.clipped)toast('有些離角色太遠的特效被裁掉了');
  }catch(e){slotInfo(id,e.message||'轉檔失敗','err');toast(e.message||'轉檔失敗');if(!trial)delete anims[id];loadClips()}
  busy--;
}
async function endTrial(save){
  if(!trial)return;const id=trial.id;
  try{const j=await api('/api/trial?do='+(save?'save':'cancel'),{method:'POST'});if(j.ok===0)throw new Error(j.err)}catch(e){toast(e.message||'連不上顯示器');return}
  trial=null;delete anims[id];markTrial();toast(save?'已換上 '+id:'取消了，維持原本的');loadClips();
}
for(const el of $$('.slot')){
  const id=el.dataset.slot,inp=el.querySelector('input');
  el.addEventListener('click',e=>{if(e.target.closest('.x')||e.target.closest('.nudge')||e.target.closest('.tbar'))return;inp.click()});
  el.querySelectorAll('.nudge button').forEach(b=>b.addEventListener('click',async e=>{
    e.stopPropagation();const ax=b.dataset.d[0],up=b.dataset.d[1]==='+',p=curPos(id),tr=trial&&trial.id===id;
    if(ax==='z')p.z=Math.max(50,Math.min(200,(p.z||100)+(up?10:-10)));else p[ax]=Math.max(-40,Math.min(40,(p[ax]||0)+(up?5:-5)));
    showPos(id);openMirror();
    try{await api('/api/set?g'+ax+'_'+(tr?'trial':id)+'='+p[ax],{method:'POST'});if(!tr)toast('螢幕播 '+id+' 6 秒，看'+(ax==='z'?'大小':'位置')+'對不對')}catch(err){toast('連不上顯示器')}}));
  el.querySelector('.tbar .ok').addEventListener('click',e=>{e.stopPropagation();endTrial(true)});
  el.querySelector('.tbar .no').addEventListener('click',e=>{e.stopPropagation();endTrial(false)});
  inp.addEventListener('change',()=>{useFile(id,inp.files[0]);inp.value=''});
  el.addEventListener('dragover',e=>{e.preventDefault();el.classList.add('drag')});
  el.addEventListener('dragleave',()=>el.classList.remove('drag'));
  el.addEventListener('drop',e=>{e.preventDefault();el.classList.remove('drag');useFile(id,e.dataTransfer.files[0])});
  el.querySelector('.x').addEventListener('click',async e=>{e.stopPropagation();if(trial&&trial.id===id){endTrial(false);return}if(!confirm('刪掉 '+id+'？'))return;try{await api('/api/clip/del?slot='+id,{method:'POST'});setAnim(id,null);slotInfo(id,'');loadClips()}catch(e){toast('刪除失敗')}});
}
loadClips();

// ---------- 即時畫面：一直跟顯示器要現在的畫面 ----------
let mirrorOn=false;
const sleep=ms=>new Promise(r=>setTimeout(r,ms));
function drawScreen(buf){
  const b=new Uint8Array(buf);
  if(b.length<8||b[0]!==83||b[1]!==67||b[2]!==82||b[3]!==49)return false;
  const w=b[4],h=b[5],sw=b[6]&1,cv=$('#mcv'),x=cv.getContext('2d'),im=x.createImageData(w,h),d=im.data;
  let p=8,i=0;const N=w*h;
  const put=v=>{if(sw)v=((v&255)<<8)|(v>>8);const o=i*4;d[o]=(v>>11)*255/31;d[o+1]=(v>>5&63)*255/63;d[o+2]=(v&31)*255/31;d[o+3]=255;i++};
  while(i<N&&p<b.length){const t=b[p++],n=(t&127)+1;
    if(t&128){const v=b[p]|b[p+1]<<8;p+=2;for(let k=0;k<n&&i<N;k++)put(v)}
    else for(let k=0;k<n&&i<N;k++){put(b[p]|b[p+1]<<8);p+=2}}
  x.putImageData(im,0,0);return true;
}
async function mirrorLoop(){
  let n=0,t0=performance.now();
  while(mirrorOn){
    if(busy){await sleep(300);continue}
    try{const r=await fetch('/api/screen',{cache:'no-store'});if(!r.ok)throw 0;
      if(drawScreen(await r.arrayBuffer())){n++;$('#mnote').textContent=''}
      const dt=performance.now()-t0;if(dt>1500){$('#mfps').textContent=(n*1000/dt).toFixed(1)+' 張/秒';n=0;t0=performance.now()}
    }catch(e){$('#mnote').textContent='讀不到畫面（顯示器韌體要 v8 以上）';await sleep(1500)}
    await sleep(30);
  }
}
function openMirror(){if(mirrorOn)return;mirrorOn=true;$('#mirror').style.display='';$('#mfps').textContent='';mirrorLoop()}
$('#mclose').addEventListener('click',()=>{mirrorOn=false;$('#mirror').style.display='none'});
$$('.mirrorBtn').forEach(b=>b.addEventListener('click',()=>mirrorOn?($('#mclose').click()):openMirror()));

// ---------- WiFi ----------
$('#scan').addEventListener('click',async()=>{$('#nets').innerHTML='<p class="note">掃描中…（約 3 秒）</p>';
  try{const l=await api('/api/scan');$('#nets').innerHTML=l.map(n=>'<div class="net" data-s="'+esc(n.ssid)+'"><span>'+esc(n.ssid)+(n.lock?' 🔒':'')+'</span><span class="note">'+(n.rssi>-60?'強':n.rssi>-75?'中':'弱')+'</span></div>').join('')||'<p class="note">沒找到，確認熱點有開、是 2.4 GHz</p>';
  $$('.net').forEach(d=>d.addEventListener('click',()=>{$('#ssid').value=d.dataset.s;$('#pass').focus()}))}catch(e){$('#nets').innerHTML='<p class="note">掃描失敗，再試一次</p>'}});
$('#savewifi').addEventListener('click',async()=>{const ssid=$('#ssid').value.trim();if(!ssid){toast('先選或輸入 WiFi 名稱');return}
  const b=new URLSearchParams({ssid,pass:$('#pass').value});
  try{const j=await api('/api/wifi',{method:'POST',body:b});$('#wifimsg').textContent=j.msg||('已儲存，顯示器正在連「'+ssid+'」。連上後設定熱點會關掉，之後用 http://claude-meter.local 打開這頁。')}catch(e){$('#wifimsg').textContent='已送出；如果這頁斷線，代表顯示器已經切到新的 WiFi 了。'}});
$('#reboot').addEventListener('click',async()=>{try{await api('/api/reboot',{method:'POST'})}catch(e){}toast('重新開機中…')});

// ---------- 韌體更新 ----------
$('#otaBtn').addEventListener('click',()=>$('#otaFile').click());
$('#otaFile').addEventListener('change',async()=>{
  const f=$('#otaFile').files[0];$('#otaFile').value='';if(!f)return;
  const msg=t=>{$('#otaMsg').textContent=t};
  const h=new Uint8Array(await f.slice(0,36).arrayBuffer());
  if(/bootloader|partitions|merged|_full/i.test(f.name)||f.size<100*1024||h[0]!==0xE9||h[32]!==0x32||h[33]!==0x54||h[34]!==0xCD||h[35]!==0xAB){msg('這個檔案不是 OTA 用的韌體：要選 claude_meter_vX.bin 或 claude_meter.ino.bin（_full.bin 請用 App 的「第一次燒錄」）');return}
  if(!st.ota){msg('目前的 Partition Scheme 不支援網頁更新，先用 USB 燒一次（Default 4MB with spiffs）');return}
  if(!confirm('要用「'+f.name+'」（'+kb(f.size)+'）更新韌體嗎？更新時不要拔電。'))return;
  busy++;$('#otaBtn').disabled=true;$('#otaProg').style.display='';const bar=$('#otaProg i');
  const fd=new FormData();fd.append('fw',f,f.name);
  const x=new XMLHttpRequest();x.open('POST','/update?size='+f.size);
  x.upload.onprogress=e=>{if(e.lengthComputable&&!APP){const p=e.loaded/e.total*100;bar.style.width=p+'%';msg('上傳中 '+p.toFixed(0)+'%')}};
  let pt=null,fin=false;if(APP)pt=setInterval(async()=>{try{const g=await api('/app/progress');if(g.total&&!fin){const p=g.done/g.total*100;bar.style.width=p+'%';msg('傳送到顯示器 '+p.toFixed(0)+'%'+(g.usb?'（USB 比較慢，大約 2～3 分鐘）':''))}}catch(e){}},700);
  x.addEventListener('loadend',()=>{fin=true;pt&&clearInterval(pt)});
  x.onload=()=>{let j={};try{j=JSON.parse(x.responseText)}catch(e){}
    if(x.status===200&&j.ok){bar.style.width='100%';msg('更新完成！顯示器正在重新開機，大約 10 秒後重新整理這頁。');setTimeout(()=>location.reload(),12000)}
    else{msg('更新失敗：'+(j.err||x.status));$('#otaBtn').disabled=false;busy--}};
  x.onerror=()=>{msg('連線中斷：如果螢幕顯示 100% 並重新開機，代表其實已經更新好了。');$('#otaBtn').disabled=false;busy--};
  x.send(fd);msg('上傳中…');
});

async function poll(){if(!busy){try{const r=await fetch('/api/state');const j=await r.json();if(r.ok)render(j);else if(APP)$('#stat').innerHTML='<span>顯示器</span><span class="warn">'+esc(j.err||'沒有連上')+'</span>'}catch(e){}}setTimeout(poll,3000)}
poll();

// ---------- 排行榜：App 裡從電腦端拿（完整名單、可以改設定），顯示器網頁從顯示器拿 ----------
const LBK=['u5','uw','td'],MEDAL=['🥇','🥈','🥉'];
let lbCfg=null,lbDirty=false;
const lbCol=p=>p<60?'#3ddc84':p<85?'#ffb020':'#ff4d4d';
function lbBar(lbl,v){return '<span>'+lbl+'</span><i><b style="width:'+(v==null||v<0?0:v)+'%;background:'+lbCol(v||0)+'"></b></i><span>'+(v==null||v<0?'--':Math.round(v)+'%')+'</span>'}
function lbRender(rows,sortKey,on,n){
  const box=$('#lbList');
  if(!on){box.innerHTML='<div class="lbe">'+(APP?'還沒打開：在下面選「開」，室友也打開後就會出現在這裡':'電腦端還沒打開排行榜（在 ClaudeMeter App 的「排行榜」打開）')+'</div>';return}
  box.innerHTML=rows.map(r=>{const v=sortKey==='td'?big(r.td||0):(r[sortKey]==null||r[sortKey]<0?'--':Math.round(r[sortKey])+'%');
    return '<div class="lbr'+(r.me?' me':'')+'"><div class="rk">'+(MEDAL[r.rank-1]&&n>1?MEDAL[r.rank-1]:r.rank)+'</div><div class="nm">'+esc(r.name||r.screen||'?')+(r.me?'<small>你</small>':'')+(r.eat?'<span class="eat" title="正在用"></span>':'')+(r.via==='net'?' <span title="跨網路">🌐</span>':'')+'</div><div class="v">'+v+'</div>'+
    '<div class="bars">'+lbBar('5h',r.u5)+lbBar('週',r.uw)+'<span>今天 '+big(r.td||0)+'</span></div></div>'}).join('')+
    (n<2?'<div class="lbe">正在找同一個網路裡的其他顯示器…</div>':'');
}
async function lbTick(){
  try{
    if(APP){
      const j=await api('/app/lb');lbCfg=j;
      lbRender(j.rows.map(r=>({rank:r.rank,name:r.name||r.screen,screen:r.screen,u5:r.u5,uw:r.uw,td:r.td,me:r.me,eat:r.eat,via:r.via})),j.sort,j.on,j.rows.length);
      $$('#lbNet button').forEach(b=>b.classList.toggle('on',b.dataset.v===(j.net?'1':'0')));
      $('#lbNetSt').textContent=j.on&&j.net?j.net_state:'';
      if(!lbDirty){$('#lbName').value=j.name;$('#lbGroup').value=j.group;$('#lbPeers').value=j.peers}
      $$('#lbOn button').forEach(b=>b.classList.toggle('on',b.dataset.v===(j.on?'1':'0')));
      $$('#lbSort button').forEach(b=>b.classList.toggle('on',b.dataset.v===j.sort));
      const me=j.rows.find(r=>r.me);
      $('#lbNote').innerHTML=j.err?'<span class="warn">'+esc(j.err)+'</span>':(j.on?(j.rows.length>1?'共 '+j.rows.length+' 台，':'')+'顯示器螢幕上你的名字是 <b>'+esc(me?me.screen:'')+'</b>':'');
      $('#lbMyIp').textContent=j.ips&&j.ips.length?'　這台電腦的 IP：'+j.ips.join('、'):'';
    }else{
      const j=await api('/api/lb');
      lbRender(j.rows.map(r=>({rank:r.r,name:r.name,u5:r.u5,uw:r.uw,td:r.td,me:r.me,eat:r.eat})),LBK[j.s]||'u5',j.on,j.n);
      $('#lbNote').textContent=j.on?'共 '+j.n+' 台（只列出前幾名和你）。要改暱稱或關掉：在電腦的 ClaudeMeter App 裡設定。':'';
    }
  }catch(e){}
  setTimeout(lbTick,APP?2500:5000);
}
async function lbSave(extra){
  const q=new URLSearchParams(Object.assign({name:$('#lbName').value,group:$('#lbGroup').value,peers:$('#lbPeers').value},extra||{}));
  try{await api('/app/lb?'+q,{method:'POST'});lbDirty=false;toast('排行榜設定已儲存')}catch(e){toast('存不起來')}
}
['#lbName','#lbGroup','#lbPeers'].forEach(id=>$(id).addEventListener('input',()=>lbDirty=true));
$('#lbSave').addEventListener('click',()=>lbSave());
$$('#lbOn button').forEach(b=>b.addEventListener('click',()=>{if(b.dataset.v==='1'&&!$('#lbName').value.trim()){toast('先取個暱稱');$('#lbName').focus();return}lbSave({on:b.dataset.v})}));
$$('#lbSort button').forEach(b=>b.addEventListener('click',()=>lbSave({sort:b.dataset.v})));
$$('#lbNet button').forEach(b=>b.addEventListener('click',()=>{if(b.dataset.v==='1'&&!$('#lbGroup').value.trim()){toast('跨網路要先填群組密語（朋友填一樣的）');$('#lbGroup').focus();return}lbSave({net:b.dataset.v})}));
setTimeout(lbTick,800);

// ---------- 在電腦 App 裡打開時：多一張「電腦端」卡片 ----------
let APP=false,logN=0;
function pcText(s){const c=s.pc;if(!s.cfg.pc_stats)return '關閉';if(!c||!Object.keys(c).length)return '讀取中…';
  const f=(v,u)=>v==null?'--':Math.round(v)+u;
  return 'CPU '+f(c.cpu,'%')+(c.ct!=null?' '+f(c.ct,'°C'):'')+'　RAM '+f(c.ram,'%')+'　GPU '+f(c.gpu,'%')+(c.gt!=null?' '+f(c.gt,'°C'):'')}
async function appTick(){
  try{
    const s=await api('/app/status');
    const u=s.usage,p=s.projects||[];
    $('#appStat').innerHTML=['顯示器',esc(s.link),'5 小時 / 每週',u?u.u5.toFixed(0)+'% / '+u.uw.toFixed(0)+'%':'—',
      '正在吃',p.length?esc(p[0][0])+'（'+esc(p[0][1])+'）'+p[0][2].toLocaleString()+' tok/min':(s.ce?'App / 網頁版':'沒有'),
      '累計 token',s.lt?s.lt.toLocaleString()+(s.lt_ready?'':'（計算中…）'):'—',
      '電腦效能',pcText(s),'登入',esc(s.login),'下次更新',esc(s.next)].map(t=>'<span>'+t+'</span>').join('');
    if(document.activeElement!==$('#ufast')){$('#ufast').value=s.cfg.usage_fast;$('#v_ufast').textContent=s.cfg.usage_fast+T(' 秒')}
    $$('#autoSeg button').forEach(b=>b.classList.toggle('on',String(+s.cfg.autostart)===b.dataset.a));
    $$('#pcSeg button').forEach(b=>b.classList.toggle('on',String(+s.cfg.pc_stats)===b.dataset.a));
    $$('#slSeg button').forEach(b=>b.classList.toggle('on',String(+s.cfg.statusline)===b.dataset.a));
    $('#appLink').textContent=s.url||'';
    const l=await api('/app/log?since='+logN);
    if(l.lines.length){const box=$('#appLog'),stick=box.scrollTop+box.clientHeight>=box.scrollHeight-8;box.textContent+=l.lines.join('');if(box.textContent.length>60000)box.textContent=box.textContent.slice(-40000);if(stick)box.scrollTop=box.scrollHeight}
    logN=l.n;
  }catch(e){}
  setTimeout(appTick,1000);
}
(async()=>{try{const r=await fetch('/app/status');if(!r.ok||!(r.headers.get('content-type')||'').includes('json'))return;const j=await r.json();if(!j.app)return;
  APP=true;$('#appCard').style.display='';$('#lbSet').style.display='';document.title='Claude 用量顯示器';
  $('header .tt').firstChild.textContent='Claude 用量顯示器';
  const act=a=>fetch('/app/do?a='+a,{method:'POST'});
  $('#appPoll').addEventListener('click',()=>{act('poll');toast('馬上更新用量')});
  $('#appLogin').addEventListener('click',()=>act('login'));
  $('#appFolder').addEventListener('click',()=>act('folder'));
  let ft=null;$('#ufast').addEventListener('input',e=>{$('#v_ufast').textContent=e.target.value+T(' 秒');clearTimeout(ft);ft=setTimeout(()=>fetch('/app/set?usage_fast='+e.target.value,{method:'POST'}),600)});
  $$('#autoSeg button').forEach(b=>b.addEventListener('click',()=>fetch('/app/set?autostart='+b.dataset.a,{method:'POST'})));
  $$('#pcSeg button').forEach(b=>b.addEventListener('click',()=>fetch('/app/set?pc_stats='+b.dataset.a,{method:'POST'})));
  $$('#slSeg button').forEach(b=>b.addEventListener('click',()=>fetch('/app/set?statusline='+b.dataset.a,{method:'POST'})));
  // App 自己更新
  const updShow=$('#updCard');updShow.style.display='';
  let updT=null,updWas='';
  async function updPoll(){
    clearTimeout(updT);let wait=5000;
    try{const u=await api('/app/update'),m=$('#updMsg'),pr=$('#updProg');
      const busy=u.state==='downloading'||u.state==='installing'||u.state==='restarting';
      m.className='note'+(u.state==='error'?' err':u.state==='new'?' warn':'');
      m.textContent=u.state==='checking'?'查詢中…':u.state==='latest'?'已經是最新版 '+u.cur:
        u.state==='new'?(u.src?'有新版 '+u.ver+'（目前 '+u.cur+'）：現在是用原始碼執行，請下載新的原始碼':'有新版 '+u.ver+'（目前 '+u.cur+'）'):
        u.state==='downloading'?'下載中 '+(u.total?Math.round(u.done/u.total*100):0)+'%':u.state==='installing'?'檢查新的 exe…':
        u.state==='restarting'?'換好了，重新開啟中…':u.state==='error'?u.msg:'目前 '+u.cur;
      $('#updGo').style.display=u.state==='new'&&!u.src?'':'none';$('#updChk').disabled=busy||u.state==='checking';
      pr.style.display=busy?'':'none';if(busy)pr.firstChild.style.width=(u.state==='downloading'&&u.total?u.done/u.total*100:100)+'%';
      if(u.state==='new'&&updWas&&updWas!=='new')toast('有新版 App '+u.ver);
      updWas=u.state;if(busy||u.state==='checking')wait=700;
      if(u.state==='restarting')updRe=u.cur;
    }catch(e){}
    if(updRe){wait=1500;try{const s=await api('/app/status');if(s.ver!==updRe){location.reload();return}}catch(e){}}  // 新版開起來就重新整理，拿新的網頁
    updT=setTimeout(updPoll,wait)}
  let updRe='';
  $('#updChk').addEventListener('click',async()=>{await fetch('/app/update?a=check',{method:'POST'});updPoll()});
  $('#updGo').addEventListener('click',async()=>{
    if(!confirm('要下載新版 App 並重新開啟嗎？大約 30～60 MB。'))return;
    const r=await (await fetch('/app/update?a=go',{method:'POST'})).json();if(!r.ok)toast(r.err);updPoll()});
  updPoll();
  // 編譯韌體
  let fwT=null;
  async function fwPoll(){
    try{const b=await api('/app/build');
      $('#fwMsg').textContent=b.msg||'';$('#fwMsg').className='note'+(b.state==='error'?' err':'');
      $('#fwTail').textContent=b.state==='error'?b.tail.join('\n'):'';
      const run=b.state==='compiling'||b.state==='uploading';
      $('#fwBuild').disabled=$('#fwOnly').disabled=run;
      const pr=$('#fwProg');pr.style.display=run?'':'none';
      if(b.state==='uploading'&&b.progress.total)pr.firstChild.style.width=(b.progress.done/b.progress.total*100)+'%';
      else if(b.state==='compiling')pr.firstChild.style.width=(30+20*Math.sin(Date.now()/600))+'%';
      if(run)fwT=setTimeout(fwPoll,800);else{busy=Math.max(0,busy-(fwT?1:0));fwT=null;if(b.state==='done')toast(b.msg)}
    }catch(e){fwT=setTimeout(fwPoll,1500)}
  }
  const fwGo=async flash=>{
    if(flash&&!confirm('要編譯目前資料夾裡的程式，然後直接更新顯示器嗎？更新時不要拔電。'))return;
    const r=await (await fetch('/app/build?flash='+(flash?1:0),{method:'POST'})).json();
    if(!r.ok){toast(r.err||'沒辦法開始');return}
    busy++;fwT=1;fwPoll();
  };
  $('#fwBuild').addEventListener('click',()=>fwGo(true));
  $('#fwOnly').addEventListener('click',()=>fwGo(false));
  // 第一次燒錄（USB）
  $('#flashCard').style.display='';$('#otaCard').style.display='none';   // App 裡只留一個入口
  let flSrc='',flFileObj=null,flT=null,flBund=null,flRel=null;
  const flNote=()=>{const n=$('#flSrcNote');
    if(flSrc==='bundled')n.textContent=flBund?'用這個 App 裡面附的韌體 '+flBund.ver+(flBund.ver===j.ver?'（跟 App 同一版）。':'（App 是 '+j.ver+'，版本不一樣：可以改用 GitHub 最新版）。'):'這個 App 沒有內附韌體，改選 GitHub 最新版或自己選檔案。';
    else if(flSrc==='github')n.textContent=!flRel||flRel.state==='checking'?'查詢 '+((flRel&&flRel.repo)||'GitHub')+' 中…':flRel.state==='ok'?'從 '+flRel.repo+' 下載 '+flRel.name+'（'+flRel.ver+'）。':(flRel.msg||'');
    else n.textContent=flFileObj?'選了 '+flFileObj.name+'（'+kb(flFileObj.size)+'）。可以選 _full.bin，或只有程式的 claude_meter_vX.bin（會配上內附的 bootloader）。':'選一個 .bin 檔（建議 _full.bin）。';
    $$('#flSrc button').forEach(b=>b.classList.toggle('on',b.dataset.s===flSrc))};
  const setSrc=v=>{flSrc=v;flNote()};
  $$('#flSrc button').forEach(b=>b.addEventListener('click',()=>{if(b.dataset.s==='file')$('#flFile').click();else{if(b.dataset.s==='github')flRelLoad(true);setSrc(b.dataset.s)}}));
  $('#flFile').addEventListener('change',()=>{const f=$('#flFile').files[0];$('#flFile').value='';if(!f)return;flFileObj=f;setSrc('file')});
  async function flRelLoad(force){try{flRel=await api('/app/flash/release',force?{method:'POST'}:undefined);flNote();
    if(flRel.state==='checking')setTimeout(()=>flRelLoad(false),1000);
    $('#flGver').textContent=flRel.state==='ok'?' '+flRel.ver:''}catch(e){}}
  async function flPorts(){
    $('#flPort').innerHTML='<option value="auto">偵測中…</option>';
    try{const r=await api('/app/flash/ports'),ps=r.ports||[],lk=ps.filter(p=>p.likely);
      $('#flPort').innerHTML=(lk.length?'<option value="auto">自動（'+esc(lk[0].port)+' '+esc(lk[0].chip||lk[0].desc)+'）</option>':'<option value="auto">沒有偵測到 ESP32</option>')+
        ps.map(p=>'<option value="'+esc(p.port)+'">'+esc(p.port)+'　'+esc(p.desc)+'</option>').join('');
      const d=$('#flDrv'),dr=r.drivers||[];
      if(dr.length){d.style.display='';d.innerHTML='偵測到 <b>'+esc(dr[0].name)+'</b>，但是驅動程式沒裝好（裝置管理員錯誤代碼 '+esc(dr[0].code)+'）。<br>① 按「下載驅動」安裝 '+esc(dr[0].chip)+' 驅動 ② 拔掉 USB 線再插回去 ③ 按「重新偵測」。<div class="seg" style="margin-top:6px"><button class="btn small" type="button" data-drv="'+esc(dr[0].chip)+'">下載驅動</button><button class="btn small" type="button" data-dm="1">打開裝置管理員</button></div>'}
      else if(!lk.length){d.style.display='';d.innerHTML='沒有偵測到 ESP32 的 USB 序列埠：<br>① 確認 USB 線插好，而且是<b>能傳資料的線</b>（有些線只能充電）<br>② 插了還是沒有，多半是沒裝 <b>CP210x 驅動</b>（ESP32 DevKit 常見的 USB 晶片；如果板子上的晶片寫 CH340，就裝 CH340 驅動）<div class="seg" style="margin-top:6px"><button class="btn small" type="button" data-drv="CP210x">下載 CP210x 驅動</button><button class="btn small" type="button" data-drv="CH340">CH340 驅動</button><button class="btn small" type="button" data-dm="1">打開裝置管理員</button></div>'}
      else d.style.display='none';
      $$('#flDrv [data-drv]').forEach(b=>b.addEventListener('click',()=>act('driver_'+b.dataset.drv)));
      $$('#flDrv [data-dm]').forEach(b=>b.addEventListener('click',()=>act('devmgr')));
    }catch(e){}}
  async function flPoll(){
    try{const f=await api('/app/flash');
      if(!flBund&&f.bundled){flBund=f.bundled;$('#flBver').textContent=' '+f.bundled.ver;if(!flSrc)setSrc('bundled')}
      const run=['prepare','download','ota','flashing'].includes(f.state);
      $('#flGo').disabled=run;$('#flRescan').disabled=run;
      $('#flMsg').textContent=f.msg||'';$('#flMsg').className='note'+(f.state==='error'?' err':'');
      $('#flTail').textContent=f.state==='error'?(f.tail||[]).join('\n'):'';
      const pr=$('#flProg');pr.style.display=run||f.state==='done'?'':'none';pr.firstChild.style.width=(f.pct||0)+'%';
      if(run)flT=setTimeout(flPoll,600);
      else if(flT){busy=Math.max(0,busy-1);flT=null;if(f.state==='done'){toast(f.msg||'更新完成！');setTimeout(flPorts,4000)}}
    }catch(e){if(flT)flT=setTimeout(flPoll,1500)}}
  $('#flRescan').addEventListener('click',flPorts);
  $('#flGo').addEventListener('click',async()=>{
    if(!flSrc){toast('先選韌體來源');return}
    if(flSrc==='file'&&!flFileObj){$('#flFile').click();return}
    if(flSrc==='bundled'&&!flBund){toast('這個 App 沒有內附韌體');return}
    const er=$('#flErase').checked;
    const us=$('#flUsb').checked||er;
    if(!confirm('要更新顯示器的韌體嗎？'+(us?'\n方法：USB 線完整燒錄':'\n方法：能用 OTA 就用 OTA，不行再用 USB 線完整燒錄')+(er?'\n（會全部清除：WiFi、設定、自訂 GIF）':'\n（WiFi、設定、自訂 GIF 會保留）')+'\n大約 30 秒～3 分鐘，過程中不要拔線。'))return;
    const q='/app/flash?src='+flSrc+'&mode='+(us?'usb':'auto')+'&port='+encodeURIComponent($('#flPort').value)+'&erase='+(er?1:0)+(flSrc==='file'?'&name='+encodeURIComponent(flFileObj.name):'');
    try{const r=await (await fetch(q,{method:'POST',body:flSrc==='file'?flFileObj:undefined})).json();
      if(!r.ok){toast(r.err||'沒辦法開始');return}}catch(e){toast('沒辦法開始');return}
    busy++;flT=1;flPoll()});
  flPorts();flRelLoad(false);
  (async()=>{await flPoll();if(!flSrc)setSrc(flBund?'bundled':'github')})();
  appTick();
}catch(e){}})();
}
</script>
<script>
// ===== 外觀動畫（只管好看，不碰設定邏輯）：快速跳轉列、卡片淡入、滑桿填色、按鈕波紋、連線燈 =====
{
const q=s=>document.querySelector(s),qa=s=>[...document.querySelectorAll(s)];
const calm=matchMedia('(prefers-reduced-motion: reduce)').matches;
document.body.classList.add('fx');
// 連線燈：看 /api/state 有沒有回來
const live=q('#live'),lt=live.querySelector('span'),f0=window.fetch;
window.fetch=function(u,o){const p=f0.apply(this,arguments);
  if(String(u).indexOf('/api/state')===0)p.then(r=>{live.className=r.ok?'ok':'bad';lt.textContent=r.ok?'已連線':'沒連上'},()=>{live.className='bad';lt.textContent='沒連上'});
  return p};
f0('/api/state').then(r=>{if(live.className!=='ok'&&live.className!=='bad'){live.className=r.ok?'ok':'bad';lt.textContent=r.ok?'已連線':'沒連上'}},()=>{live.className='bad';lt.textContent='沒連上'});
// 滑桿：左邊填色跟著值走
const fill=r=>r.style.setProperty('--p',((r.value-r.min)/(r.max-r.min)*100)+'%');
document.addEventListener('input',e=>{if(e.target.type==='range')fill(e.target)});
// 數值變了跳一下
const mo=new MutationObserver(ms=>{for(const m of ms){const b=m.target.nodeType===3?m.target.parentNode:m.target;if(!b||!b.classList||b.dataset.old===b.textContent)continue;const first=b.dataset.old===undefined;b.dataset.old=b.textContent;if(first||calm)continue;b.classList.remove('bump');void b.offsetWidth;b.classList.add('bump');clearTimeout(b.bt);b.bt=setTimeout(()=>b.classList.remove('bump'),220)}});
qa('.row b').forEach(b=>mo.observe(b,{childList:true,characterData:true,subtree:true}));
// 按鈕波紋
document.addEventListener('pointerdown',e=>{const b=e.target.closest('.seg button,.btn,.tbar button');if(!b||b.disabled||calm)return;const r=b.getBoundingClientRect(),d=Math.max(r.width,r.height),s=document.createElement('span');s.className='rip';s.style.cssText='width:'+d+'px;height:'+d+'px;left:'+(e.clientX-r.left-d/2)+'px;top:'+(e.clientY-r.top-d/2)+'px';b.appendChild(s);setTimeout(()=>s.remove(),650)});
// 卡片捲到才淡入
const cards=qa('main .card');
if('IntersectionObserver' in window&&!calm){
  var io=new IntersectionObserver(es=>es.forEach(en=>{if(en.isIntersecting){const c=en.target;setTimeout(()=>c.classList.remove('rv'),c.dataset.d||0);io.unobserve(c)}}),{threshold:.06});
  cards.forEach(c=>{c.classList.add('rv');io.observe(c)})}
// 分組：電腦上是左邊側欄（展開目前這組的卡片清單），手機上是上方一排
const nav=q('#jump'),panes=qa('.pane'),subs=[];
const grps=panes.map((p,i)=>{const g=document.createElement('div');g.className='grp';
  g.innerHTML='<a class="tab" href="#'+p.id+'"><i>'+p.dataset.i+'</i><span>'+p.dataset.t+'</span></a><div class="subs"></div>';
  [...p.querySelectorAll('.card')].forEach((c,k)=>{c.id=c.id||p.id+'c'+k;const a=document.createElement('a');a.href='#'+c.id;a.textContent=c.querySelector('h2').dataset.n;a.dataset.c=c.id;g.lastChild.appendChild(a);subs.push([a,c,i])});
  nav.appendChild(g);return g});
let cur=-1;
function show(i,keep){if(i===cur)return;cur=i;panes.forEach((p,k)=>p.classList.toggle('on',k===i));grps.forEach((g,k)=>g.classList.toggle('on',k===i));
  [...panes[i].querySelectorAll('.card.rv')].forEach((c,k)=>c.dataset.d=50*k);
  try{localStorage.cmTab=i}catch(e){}if(!keep)scrollTo({top:0});tick()}
nav.addEventListener('click',e=>{const a=e.target.closest('a');if(!a)return;e.preventDefault();const i=grps.indexOf(a.closest('.grp'));
  if(a.dataset.c){show(i,1);q('#'+a.dataset.c).scrollIntoView({behavior:calm?'auto':'smooth'})}else if(i===cur)scrollTo({top:0,behavior:calm?'auto':'smooth'});else show(i)});
function tick(){
  qa('input[type=range]').forEach(fill);
  const y=scrollY+150;let on=null;
  subs.forEach(([a,c,i])=>{const vis=c.style.display!=='none';a.style.display=vis?'':'none';if(i===cur&&vis&&c.offsetTop<=y)on=a});
  if(!on){const f=subs.find(([a,c,i])=>i===cur&&c.style.display!=='none');on=f&&f[0]}
  subs.forEach(([a])=>a.classList.toggle('on',a===on));
  q('#totop').classList.toggle('show',scrollY>600)}
let tq=0;addEventListener('scroll',()=>{if(!tq){tq=1;requestAnimationFrame(()=>{tq=0;tick()})}},{passive:true});
setInterval(tick,600);
{let t=0;try{t=+(localStorage.cmTab||0)}catch(e){}const h=location.hash&&q(location.hash);if(h){const p=h.closest('.pane');if(p)t=panes.indexOf(p)}show(t>=0&&t<panes.length?t:0,1)}
const hh=()=>document.documentElement.style.setProperty('--hh',q('header').offsetHeight+'px');addEventListener('resize',hh);addEventListener('cm-lang',()=>setTimeout(hh));hh();
q('#totop').addEventListener('click',()=>scrollTo({top:0,behavior:calm?'auto':'smooth'}));
}
</script></body></html>
)rawliteral";
