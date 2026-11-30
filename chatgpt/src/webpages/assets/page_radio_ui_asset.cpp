#include "page_radio_ui_asset.h"

const char PAGE_RADIO_UI[] PROGMEM = R"HTML(
<style>
:root{--bg-0:#0B1024;--bg-1:#111735;--bg-2:#151B38;--bg-3:#1A2148;--tx:#F5F7FF;--tx2:#9AA6C7;--tx3:#8B96B3;--ac:#FF1680;--ac2:#00D9FF;--ac-dim:rgba(255,22,128,.14);--ac-glow:rgba(255,22,128,.35);--cy:#00d9ff;--cy-bright:#33e0ff;--cy-tx:#b8f0ff;--cy-line:rgba(0,217,255,.45);--cy-line-soft:rgba(0,217,255,.18);--cy-glow:rgba(0,217,255,.25);--mg-line:rgba(255,22,128,.5);--btn:#FF1680;--btn-bright:#ff4d8f;--btn-tx:#ffc2d8;--btn-line:rgba(255,22,128,.5);--btn-line-soft:rgba(255,22,128,.2);--btn-glow:rgba(255,22,128,.25);--btn-edge:#6e0d31;--am-edge:#6b3008;--rd-edge:#6b1515;--bdr:rgba(0,217,255,.12);--bdr2:rgba(255,22,128,.2);--r:12px;--r-sm:7px;--fs:13px}
*{box-sizing:border-box;margin:0;padding:0}
html,body{height:100%;width:100%;min-height:0}
body{background:radial-gradient(130% 130% at 50% 40%,#171c40 0%,#0e1229 50%,#0a0d1f 100%);color:var(--tx);font-family:'Inter',system-ui,-apple-system,BlinkMacSystemFont,'Segoe UI',Roboto,sans-serif;overflow:hidden;height:100vh;height:100dvh;width:100vw;font-size:var(--fs);display:flex;align-items:center;justify-content:center;padding:max(10px,env(safe-area-inset-top,10px)) 10px max(10px,env(safe-area-inset-bottom,10px)) 10px;-webkit-font-smoothing:antialiased}
#app{display:grid;grid-template-rows:auto 1fr auto;height:100%;height:100dvh;max-height:100dvh;width:100%;max-width:780px;margin:0 auto;position:relative;background:radial-gradient(62% 46% at 50% 20%,rgba(48,64,138,.34) 0%,rgba(22,27,62,0) 62%),linear-gradient(180deg,var(--bg-1) 0%,var(--bg-0) 100%);border:1px solid var(--cy-line-soft);border-radius:18px;box-shadow:0 0 0 1px rgba(0,0,0,.7),0 0 30px rgba(0,217,255,.12),0 16px 64px rgba(0,0,0,.75);overflow:hidden}
.pg-hdr{display:flex;align-items:center;justify-content:center;gap:12px;padding:14px 16px 4px;font-size:22px;font-weight:700;letter-spacing:1px;color:#F7F6FF;text-align:center;text-shadow:0 0 4px rgba(255,255,255,.4),0 0 9px rgba(0,210,255,.28),0 1px 18px rgba(255,20,110,.16)}
.pg-hdr::before{content:'';width:10px;height:10px;border-radius:50%;background:var(--ac);box-shadow:0 0 8px var(--ac-glow);animation:pulse 2.5s ease-in-out infinite}
@keyframes pulse{0%,100%{opacity:.5;transform:scale(1)}50%{opacity:1;transform:scale(1.15)}}
#app.play .pg-hdr::before{background:#27e89a;box-shadow:0 0 10px rgba(39,232,154,.6),0 0 24px rgba(39,232,154,.25)}
#app.buffering .pg-hdr::before{background:#f59e0b;box-shadow:0 0 10px rgba(245,158,11,.6),0 0 24px rgba(245,158,11,.25);animation:pulse .8s ease-in-out infinite}
#app.offline .pg-hdr::before{background:#ff3d52;box-shadow:0 0 10px rgba(255,61,82,.6),0 0 24px rgba(255,61,82,.25);animation:none;opacity:1}
.pg-hdr .hd-ic,.pg-hdr .hd-ic2{display:inline-block;font-size:28px;line-height:1;opacity:.75;text-shadow:0 0 8px rgba(0,217,255,.35),0 0 18px rgba(255,22,128,.18);transition:opacity .25s}
#app.play .pg-hdr .hd-ic{opacity:1;text-shadow:0 0 10px rgba(0,217,255,.5),0 0 22px rgba(255,23,111,.3);animation:emojiDance 1.1s ease-in-out infinite}
#app.play .pg-hdr .hd-ic2{opacity:1;text-shadow:0 0 10px rgba(0,217,255,.5),0 0 22px rgba(255,23,111,.3);animation:emojiDance 1.1s ease-in-out infinite reverse}
.ps{position:relative;flex:1;overflow:hidden;min-height:0}
.pn{position:absolute;inset:0;padding:14px 14px 6px;opacity:0;pointer-events:none;transition:opacity .25s ease;overflow-y:auto;overflow-x:hidden;scrollbar-width:thin;scrollbar-color:var(--bdr2) transparent}
.pn.on{opacity:1;pointer-events:auto}
.pn.no-lib .sr,.pn.no-lib .sec-h,.pn.no-lib .list{display:none}.pn.no-lib #libNoAvail{display:block}
#pnPlay{overflow:hidden;display:flex;flex-direction:column;align-items:center;justify-content:flex-start;gap:14px;padding:8px 14px 12px}
.pn::-webkit-scrollbar{width:3px}
.pn::-webkit-scrollbar-thumb{background:rgba(255,23,111,.12);border-radius:2px}
.pn::-webkit-scrollbar-thumb:hover{background:rgba(255,23,111,.25)}
.pn::-webkit-scrollbar-track{background:transparent}
.bn{display:flex;justify-content:center;gap:6px;padding:6px 8px calc(10px + env(safe-area-inset-bottom,0px));z-index:10}
.nb{flex:1;padding:4px 2px!important;border:1px solid rgba(255,23,111,.1);background:linear-gradient(180deg,rgba(13,5,10,.95) 0%,rgba(7,2,5,.98) 100%);color:var(--tx3);font-size:11px!important;font-weight:600;cursor:pointer;display:flex;flex-direction:column;align-items:center;gap:2px;transition:all .15s;text-transform:uppercase;letter-spacing:.4px;border-radius:10px!important;position:relative;font-family:inherit;box-shadow:inset 0 1px 0 rgba(255,22,128,.1),inset 0 -3px 6px rgba(0,0,0,.5),0 2px 0 rgba(110,13,49,.6),0 4px 8px rgba(0,0,0,.4)}
.nb:hover{color:var(--tx2)}
.nb.on{color:var(--ac);border-color:var(--mg-line);background:linear-gradient(180deg,rgba(255,23,111,.12) 0%,rgba(7,2,5,.98) 100%);box-shadow:inset 0 1px 0 rgba(255,23,111,.18),inset 0 -3px 6px rgba(0,0,0,.5),0 2px 0 var(--btn-edge),0 4px 8px rgba(0,0,0,.4),0 0 14px var(--ac-dim)}
.nb.on::before{content:'';position:absolute;top:-3px;left:50%;transform:translateX(-50%);width:20px;height:2px;background:var(--ac);border-radius:0 0 2px 2px;box-shadow:0 0 6px var(--ac-glow)}
.nb:active{background:linear-gradient(180deg,rgba(255,23,111,.25) 0%,rgba(50,10,24,.98) 100%);color:#fff;box-shadow:inset 0 3px 6px rgba(0,0,0,.5),0 1px 2px rgba(0,0,0,.4);transform:translateY(2px)}
.nb .ni{font-size:18px;line-height:1;display:block}
.sec-h{display:flex;align-items:center;justify-content:space-between;margin:6px 4px 10px;padding-bottom:8px;border-bottom:1px solid var(--bdr)}
.sec-h h3{font-size:11px;font-weight:600;color:var(--tx2);text-transform:uppercase;letter-spacing:1px;border:none;margin:0;padding:0}
.sec-h .count{font-size:11px;color:var(--tx3);background:var(--bg-1);border:1px solid rgba(255,23,111,.15);padding:2px 8px;border-radius:8px;font-variant-numeric:tabular-nums}
.sec-t{display:flex;align-items:center;justify-content:space-between;margin:12px 4px 6px;padding:8px 4px!important;cursor:pointer;font-size:11px!important;font-weight:600;color:var(--tx2);text-transform:uppercase;letter-spacing:1px;border:1px solid var(--btn-line-soft);border-radius:10px!important;background:linear-gradient(180deg,rgba(32,10,22,.72) 0%,rgba(12,4,10,.88) 100%);box-shadow:inset 0 1px 0 rgba(255,140,170,.12),inset 0 -4px 8px rgba(0,0,0,.4),0 2px 0 var(--btn-edge),0 4px 8px rgba(0,0,0,.4),0 0 12px rgba(255,61,107,.08);user-select:none}
.resume-ctrl{display:flex;gap:8px;margin:10px 4px 6px;flex-wrap:wrap}
.resume-btn{flex:1;min-width:0;padding:8px 10px!important;border-radius:10px!important;border:1px solid rgba(0,229,255,.35);background:rgba(0,229,255,.05);color:#00e5ff;font-size:11px!important;font-weight:600;cursor:pointer;transition:all .12s;font-family:inherit;box-shadow:0 0 8px rgba(0,229,255,.15)}
.resume-btn:hover{background:rgba(0,229,255,.14);color:#7ef0ff;border-color:#00e5ff;box-shadow:0 0 12px rgba(0,229,255,.45)}
.resume-btn.on{background:rgba(0,229,255,.16);color:#7ef0ff;border-color:#00e5ff;box-shadow:0 0 10px rgba(0,229,255,.5)}
.resume-btn.off{color:rgba(255,71,87,.9);border-color:rgba(255,71,87,.4);background:rgba(255,71,87,.06);box-shadow:0 0 8px rgba(255,71,87,.15)}
.sec-t:hover{color:#fff;background:rgba(255,140,170,.09)}
.sec-t:active{color:#fff;background:linear-gradient(180deg,rgba(90,20,44,.9) 0%,rgba(50,10,24,.95) 100%);box-shadow:inset 0 4px 8px rgba(0,0,0,.45),0 1px 2px rgba(0,0,0,.35);transform:translateY(2px)}
.sec-t .sec-x{font-size:11px;color:var(--tx3);transition:transform .2s}
.sec-t.open .sec-x{transform:rotate(180deg)}
.sec-t::before{content:'';display:inline-block;width:10px;height:10px;border-radius:50%;background:var(--ac);box-shadow:0 0 8px var(--ac-glow);margin-right:8px;opacity:.8}
.sr{display:flex;gap:6px;margin-bottom:12px;position:relative}
.sr input{flex:1;padding:10px 14px 10px 36px;border-radius:24px;border:1px solid var(--cy-line-soft);background:rgba(10,13,42,.7);color:var(--tx);font-size:13px;outline:none;transition:all .2s;font-family:inherit}
.sr input::placeholder{color:var(--tx3)}
.sr input:focus{border-color:var(--mg-line);background:rgba(120,150,255,.06);box-shadow:0 0 0 3px var(--ac-dim),0 0 14px var(--ac-glow)}
.sr::before{content:'\1F50D';position:absolute;left:14px;top:50%;transform:translateY(-50%);font-size:13px;opacity:.5;pointer-events:none}
.em{font-size:12px;color:var(--tx3);text-align:center;padding:40px 16px;font-style:italic}
.it{display:flex;align-items:center;gap:8px;padding:6px 4px;border-radius:8px;cursor:pointer;transition:background .15s;min-height:42px;background:transparent}
.it:hover{background:rgba(255,23,111,.04)}
.it:active{background:rgba(255,23,111,.07)}
.it .ic{font-size:14px;color:var(--tx3);width:28px;height:28px;display:flex;align-items:center;justify-content:center;flex-shrink:0;background:var(--bg-1);border:1px solid rgba(0,217,255,.08);border-radius:6px;overflow:hidden}
.it .ic img{width:100%;height:100%;object-fit:cover;display:block}
.it .ic.fc{width:44px;height:44px;font-size:20px;border-radius:9px;overflow:hidden}
.it .ic.fc img{width:100%;height:100%;object-fit:cover;display:block}
.it .nm{font-size:13px;color:var(--tx);flex:1;white-space:nowrap;overflow:hidden;text-overflow:ellipsis;font-weight:500}
.it.itds .nm{display:flex;flex-direction:column;justify-content:center;gap:1px;white-space:normal;overflow:hidden}
.it.itds .nm .nm-t{width:100%;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
.it.itds .nm .nm-s{width:100%;font-size:11px;color:var(--tx3);white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
.it .act{font-size:13px!important;padding:0 6px!important;min-width:28px!important;height:28px!important;border-radius:8px!important;cursor:pointer;flex-shrink:0;transition:all .12s;border:1px solid rgba(0,229,255,.45);background:rgba(0,229,255,.06);color:#00e5ff;font-weight:600;font-family:inherit;display:inline-flex;align-items:center;justify-content:center;box-shadow:0 0 8px rgba(0,229,255,.22)}
.it .act:hover{background:rgba(0,229,255,.14);color:#7ef0ff;border-color:#00e5ff;box-shadow:0 0 12px rgba(0,229,255,.5)}
.it .act:active{background:#00e5ff;color:#00131a;border-color:#7ef0ff;box-shadow:0 0 16px rgba(0,229,255,.7)}
.it .act.addf{font-size:18px!important;width:28px!important;min-width:28px!important;height:28px!important;padding:0!important;color:rgba(255,220,40,0.72);border-color:rgba(250,204,21,0.35);background:rgba(250,204,21,0.05);box-shadow:0 0 6px rgba(250,204,21,0.12)}
.it .act.addf:hover{color:rgba(255,220,40,1);border-color:rgba(250,204,21,0.65);box-shadow:0 0 10px rgba(250,204,21,0.35)}
.it .act.addf.on{color:rgba(255,220,40,1);border-color:rgba(250,204,21,0.95);background:rgba(250,204,21,0.18);box-shadow:0 0 10px rgba(250,204,21,0.7)}
.it .act.addf.on:hover{color:#ffe14d;border-color:rgba(255,220,40,1);box-shadow:0 0 14px rgba(250,204,21,0.9)}
.it .act.addf:active{color:rgba(255,220,40,1);transform:scale(.9)}
.it .delf{font-size:12px!important;width:26px!important;min-width:26px!important;height:26px!important;padding:0!important;border-radius:8px!important;cursor:pointer;flex-shrink:0;border:1px solid rgba(255,71,87,.45);background:rgba(255,71,87,.06);color:#ff4757;font-weight:600;transition:all .12s;font-family:inherit;display:inline-flex;align-items:center;justify-content:center;box-shadow:0 0 8px rgba(255,71,87,.2)}
.it .delf:hover{background:rgba(255,71,87,.15);color:#ff7a86;border-color:#ff4757;box-shadow:0 0 12px rgba(255,71,87,.45)}
.it .delf:active{background:#ff4757;color:#fff;border-color:#ff7a86;box-shadow:0 0 14px rgba(255,71,87,.6);transform:translateY(2px)}
.ab-wrap{position:relative;flex:0 0 auto;width:min(340px,56vh);height:min(340px,56vh);margin:0 auto;margin-top:24px}
.ab-wrap::before{content:'';position:absolute;inset:-28px;border-radius:50%;z-index:0;pointer-events:none;background:radial-gradient(circle,rgba(0,217,255,.24) 0%,rgba(100,130,255,.17) 32%,rgba(255,22,128,.11) 54%,rgba(0,0,0,0) 70%);filter:blur(14px)}
.pb{display:flex;flex-direction:column;align-items:center;gap:4px;padding:4px 0 0}
.ring{position:absolute;inset:-8px;border-radius:50%;z-index:0;pointer-events:none;opacity:0;transition:opacity .5s;background:conic-gradient(from 0deg,transparent 0deg 22deg,rgba(255,23,111,.95) 48deg 105deg,transparent 118deg 168deg,rgba(0,217,255,.75) 193deg 247deg,transparent 260deg 360deg);-webkit-mask:radial-gradient(farthest-side,transparent calc(100% - 10px),#000 calc(100% - 3px));mask:radial-gradient(farthest-side,transparent calc(100% - 10px),#000 calc(100% - 3px));filter:drop-shadow(0 0 8px rgba(255,23,111,.55)) drop-shadow(0 0 26px rgba(255,23,111,.3)) drop-shadow(0 0 8px rgba(0,217,255,.5)) drop-shadow(0 0 24px rgba(0,217,255,.25))}
#app.play .ring{opacity:1;animation:ringSpin 4s linear infinite}
.ab{position:relative;width:100%;height:100%;border-radius:50%!important;background:radial-gradient(circle at 50% 50%,rgba(0,0,0,0) 0%,rgba(0,0,0,0) 42%,rgba(0,0,0,.45) 50%,rgba(0,0,0,.78) 68%,rgba(0,0,0,.55) 100%),radial-gradient(100% 100% at 32% 24%,rgba(160,180,255,.08) 0%,rgba(160,180,255,0) 52%),repeating-radial-gradient(circle at 50% 50%,rgba(255,255,255,.07) 0px,rgba(255,255,255,.07) 1px,rgba(255,255,255,0) 1.7px,rgba(255,255,255,0) 3.8px),radial-gradient(circle at 50% 50%,#101017 0%,#08080d 48%,#000 100%);display:flex;align-items:center;justify-content:center;cursor:pointer;overflow:hidden!important;box-shadow:inset 0 0 58px rgba(0,0,0,.85),inset 0 0 12px rgba(0,0,0,.95),0 0 0 1px rgba(255,255,255,.14),0 0 0 3px rgba(0,217,255,.5),0 0 0 4px rgba(0,0,0,.6),0 0 0 7px rgba(255,23,111,.45),0 0 0 8px rgba(0,0,0,.5),0 0 32px rgba(0,217,255,.4),0 0 72px rgba(255,23,111,.28),0 8px 34px rgba(0,0,0,.65)}
.ab::before{content:'';position:absolute;inset:30%;border-radius:50%;pointer-events:none;background:#c8961e;border:1px solid rgba(0,0,0,.25);box-shadow:inset 0 0 14px rgba(0,0,0,.35)}
.ab::after{content:'';position:absolute;width:6%;height:6%;border-radius:50%;background:radial-gradient(circle,#050508 30%,#000 100%);box-shadow:inset 0 1px 2px rgba(255,255,255,.08),0 0 4px rgba(0,0,0,.8);z-index:2}
.ab .na{position:relative;z-index:3;font-size:58px;color:#fff;opacity:.97;text-shadow:0 2px 0 rgba(0,0,0,.7),0 4px 8px rgba(0,0,0,.5),0 0 12px rgba(0,217,255,.45),0 0 30px rgba(255,23,111,.25)}
.ab.playing{animation:spin 20s linear infinite;box-shadow:0 0 0 1px rgba(0,217,255,.65),0 0 0 5px #05060d,0 0 0 6px rgba(0,217,255,.45),0 0 46px rgba(0,217,255,.55),0 0 100px rgba(255,23,111,.42),0 8px 42px rgba(0,0,0,.65)}
#artImg{position:absolute;inset:0;width:100%;height:100%;object-fit:cover;border-radius:50%;z-index:1;box-shadow:0 0 0 2px rgba(0,0,0,.5),0 0 0 3px rgba(255,255,255,.06),0 0 18px rgba(0,0,0,.45)}
/* Artwork overlay: a station favicon sits as a circular label on the vinyl
   (.art), but an embedded album cover (.art-full) REPLACES the vinyl with a
   STATIC SQUARE cover — the disc, grooves, label and spin animation are all
   removed so only the artwork shows and it never rotates. */
.ab-wrap.art #artImg{inset:18%;width:64%;height:64%;border-radius:50%;margin:auto}
.ab-wrap.art-full #artImg{inset:0;width:100%;height:100%;margin:0;border-radius:12px}
.ab-wrap.art-full .ab{background:none;box-shadow:none;animation:none;border-radius:0;overflow:visible}
.ab-wrap.art-full .ab::before,.ab-wrap.art-full .ab::after,.ab-wrap.art-full .ab .na{display:none}
.ab-wrap.art-full .ring{display:none}
.ab.playing .na{animation:emojiDance 1.1s ease-in-out infinite}
@keyframes emojiDance{0%,100%{transform:translateY(0) rotate(-8deg)}50%{transform:translateY(-10px) rotate(8deg)}}
@keyframes spin{from{transform:rotate(0)}to{transform:rotate(360deg)}}
@keyframes ringSpin{from{transform:rotate(0)}to{transform:rotate(360deg)}}
.meta{text-align:center;width:100%;padding:0 8px;margin-top:48px}
.meta .st{font-size:11px;font-weight:700;color:var(--ac);text-transform:uppercase;letter-spacing:1.4px;margin-bottom:2px;white-space:nowrap;overflow:hidden;text-overflow:ellipsis;max-width:100%;text-shadow:0 0 8px var(--ac-glow)}
.meta .st:empty{display:none}
.ti{font-size:clamp(15px,3.5vw,20px);font-weight:700;color:var(--tx);word-break:break-word;max-width:100%;letter-spacing:.2px;line-height:1.25;margin-bottom:4px}
.ar{font-size:clamp(11px,1.4vw,13px);color:var(--tx2);max-width:100%;font-weight:400}
.mt{font-size:11px;color:var(--tx3);text-transform:uppercase;letter-spacing:.8px;margin-top:2px}
.mt:empty{display:none}
.viz{display:none;align-items:flex-end;justify-content:center;gap:3px;height:20px;width:100%;max-width:140px;margin:2px auto 0}
.viz.on{display:flex}
.viz span{flex:1;max-width:6px;border-radius:1px;background:linear-gradient(180deg,var(--ac2) 0%,var(--ac) 45%,var(--ac) 100%);box-shadow:0 0 6px var(--ac-glow);animation:eqB .7s ease-in-out infinite;transform-origin:bottom;opacity:.9}
.viz span:nth-child(1){height:35%;animation-delay:-.5s}
.viz span:nth-child(2){height:90%;animation-delay:-.3s}
.viz span:nth-child(3){height:60%;animation-delay:-.1s}
.viz span:nth-child(4){height:100%;animation-delay:-.7s}
.viz span:nth-child(5){height:45%;animation-delay:-.2s}
.viz span:nth-child(6){height:75%;animation-delay:-.6s}
.viz span:nth-child(7){height:55%;animation-delay:-.4s}
.pr{display:flex;align-items:center;gap:10px;width:100%;max-width:340px;padding:0 6px;margin-top:2px}
.pr .pt{font-size:11px;color:var(--tx3);font-variant-numeric:tabular-nums;min-width:32px;text-align:center;font-weight:500}
.pr .pbar{flex:1;height:4px;border-radius:2px;background:linear-gradient(90deg,rgba(0,217,255,.14) 0%,rgba(120,150,255,.12) 55%,rgba(255,22,128,.13) 100%);position:relative;cursor:pointer;transition:height .15s;box-shadow:inset 0 0 4px rgba(0,0,0,.4)}
.pr .pbar:hover{height:6px}
.pr .pbar .pf{height:100%;border-radius:2px;background:linear-gradient(90deg,var(--ac) 0%,var(--ac2) 82%,#ff3d8b 100%);width:0%;transition:width .3s;box-shadow:0 0 12px var(--ac-glow)}
.pr .pbar.streaming .pf{width:100%!important;background:linear-gradient(90deg,var(--ac) 30%,var(--ac2) 50%,var(--ac) 70%);background-size:200% 100%;animation:streamShimmer 2s ease-in-out infinite}
@keyframes streamShimmer{0%{background-position:200% 0}100%{background-position:-200% 0}}
.ct{display:flex;align-items:center;justify-content:center;gap:6px;padding:2px 0 0;width:100%;max-width:560px;margin:0 auto}
.ct button{flex:1;min-height:36px!important;border-radius:10px!important;border:1px solid var(--btn-line);background:linear-gradient(180deg,#3a0d1e 0%,#14040c 100%);color:var(--btn-tx);font-size:18px!important;cursor:pointer;display:inline-flex;align-items:center;justify-content:center;transition:all .12s;font-family:inherit;padding:0 5px!important;box-shadow:inset 0 1px 0 rgba(255,140,170,.22),inset 0 -5px 10px rgba(0,0,0,.65),0 3px 0 var(--btn-edge),0 5px 14px rgba(0,0,0,.55),0 0 14px var(--btn-glow)}
.ct button:hover{background:linear-gradient(180deg,#47122a 0%,#20060e 100%);color:#fff;transform:translateY(-1px);border-color:var(--btn-bright);box-shadow:inset 0 1px 0 rgba(255,150,180,.26),inset 0 -5px 10px rgba(0,0,0,.65),0 3px 0 var(--btn-edge),0 5px 14px rgba(0,0,0,.5),0 0 18px var(--btn-glow)}
.ct button:active{background:linear-gradient(180deg,#ff3d6b 0%,#c0153f 100%);color:#fff;border-color:var(--btn-bright);transform:translateY(3px);box-shadow:inset 0 4px 8px rgba(0,0,0,.5),0 1px 2px rgba(0,0,0,.4)}
.ct .pl{flex:1.15;background:linear-gradient(135deg,var(--ac) 0%,#c41252 100%);color:#fff;font-size:24px!important;font-weight:700;border:1px solid rgba(0,217,255,.45);box-shadow:inset 0 1px 0 rgba(255,255,255,.22),inset 0 -4px 8px rgba(0,0,0,.35),0 3px 0 var(--btn-edge),0 5px 14px rgba(0,0,0,.45),0 0 10px rgba(0,217,255,.15),0 2px 20px rgba(255,22,128,.32)}
.ct .pl:hover{background:linear-gradient(135deg,var(--ac2) 0%,var(--ac) 100%);box-shadow:inset 0 1px 0 rgba(255,255,255,.32),inset 0 -5px 10px rgba(0,0,0,.4),0 3px 0 var(--btn-edge),0 5px 14px rgba(0,0,0,.5),0 0 12px rgba(0,217,255,.25),0 4px 28px var(--ac-glow);transform:translateY(-1px) scale(1.01)}
.ct .pl:active{background:linear-gradient(135deg,#ff3d6b 0%,var(--ac) 100%);transform:translateY(3px) scale(.98);box-shadow:inset 0 5px 9px rgba(0,0,0,.5),0 1px 2px rgba(0,0,0,.4)}
.md{display:flex;gap:12px;justify-content:center;margin-top:2px}
.md button{padding:6px 15px!important;border-radius:11px!important;border:1px solid var(--btn-line);background:linear-gradient(180deg,#3a0d1e 0%,#14040c 100%);color:var(--btn-tx);font-size:11px!important;cursor:pointer;transition:all .12s;text-transform:uppercase;letter-spacing:.4px;font-weight:600;font-family:inherit;box-shadow:inset 0 1px 0 rgba(255,140,170,.2),inset 0 -5px 9px rgba(0,0,0,.6),0 2px 0 var(--btn-edge),0 4px 10px rgba(0,0,0,.5),0 0 10px var(--btn-glow)}
.md button:hover{color:#fff;background:linear-gradient(180deg,#47122a 0%,#20060e 100%)}
.md button:active{background:linear-gradient(180deg,#ff3d6b 0%,#c0153f 100%);color:#fff;box-shadow:inset 0 4px 8px rgba(0,0,0,.5),0 1px 2px rgba(0,0,0,.4);transform:translateY(2px)}
.md button.on{color:var(--ac);border-color:var(--ac);background:linear-gradient(180deg,rgba(255,22,128,.16) 0%,rgba(255,22,128,.06) 100%);box-shadow:0 0 0 1px var(--ac-dim),0 0 0 1px rgba(0,217,255,.12),0 0 16px var(--ac-glow),inset 0 -2px 4px rgba(0,0,0,.3)}
.md .eqb{margin-left:10px}
.vol-ctrl{display:flex;align-items:center;justify-content:center;gap:16px;padding:4px 0}
.vol-btn{width:36px!important;height:36px!important;border-radius:50%!important;border:1px solid var(--btn-line);background:linear-gradient(180deg,#3a0d1e 0%,#14040c 100%);color:var(--btn-tx);font-size:17px!important;cursor:pointer;display:flex;align-items:center;justify-content:center;transition:all .15s;font-family:inherit;padding:0!important;box-shadow:inset 0 1px 0 rgba(255,140,170,.2),inset 0 -5px 9px rgba(0,0,0,.6),0 2px 0 var(--btn-edge),0 4px 10px rgba(0,0,0,.5),0 0 10px var(--btn-glow)}
.vol-btn:hover{background:linear-gradient(180deg,#47122a 0%,#20060e 100%);color:#fff;box-shadow:inset 0 1px 0 rgba(255,150,180,.24),inset 0 -5px 9px rgba(0,0,0,.6),0 2px 0 var(--btn-edge),0 4px 12px rgba(0,0,0,.5),0 0 14px var(--btn-glow)}
.vol-btn:active{background:linear-gradient(180deg,#ff3d6b 0%,#c0153f 100%);color:#fff;transform:translateY(2px);box-shadow:inset 0 4px 8px rgba(0,0,0,.5),0 1px 2px rgba(0,0,0,.4)}
.vol-val{font-size:16px;color:var(--ac);font-variant-numeric:tabular-nums;text-align:center;font-weight:700;min-width:40px;letter-spacing:.5px}
.vol-val::after{content:'%';font-size:11px;color:var(--tx3);margin-left:1px;font-weight:500}
.vol-bar{width:100px;height:4px;border-radius:2px;background:linear-gradient(90deg,rgba(0,217,255,.16) 0%,rgba(120,150,255,.12) 50%,rgba(255,22,128,.14) 100%);position:relative;cursor:pointer;transition:height .15s;box-shadow:inset 0 0 3px rgba(0,0,0,.4)}
.vol-bar:hover{height:6px}
.vol-bar .vol-fill{height:100%;border-radius:2px;background:linear-gradient(90deg,var(--ac) 0%,var(--ac2) 82%,#ff3d8b 100%);width:30%;transition:width .15s;box-shadow:0 0 8px var(--ac-glow)}
.up{display:flex;gap:8px;width:100%;max-width:640px;margin:4px auto 0}
.up input{flex:1;padding:11px 16px;border-radius:14px;border:1px solid var(--btn-line);background:linear-gradient(180deg,rgba(13,5,12,.8) 0%,rgba(7,3,6,.9) 100%);color:var(--tx);font-size:13px;outline:none;min-width:0;font-family:inherit;transition:all .15s;box-shadow:inset 0 1px 0 rgba(255,23,111,.08),inset 0 -3px 6px rgba(0,0,0,.4),0 2px 8px rgba(0,0,0,.3),0 0 8px var(--btn-glow)}
.up input::placeholder{color:var(--tx3)}
.up input:focus{border-color:var(--ac);background:rgba(20,5,12,.8);box-shadow:inset 0 1px 0 rgba(255,22,128,.1),0 0 0 3px var(--ac-dim),0 0 8px rgba(0,217,255,.2),0 0 16px var(--btn-glow)}
.up button{padding:5px 12px!important;border-radius:12px!important;border:1px solid var(--btn-line);background:linear-gradient(180deg,#3a0d1e 0%,#14040c 100%);color:#fff;font-size:11px!important;cursor:pointer;white-space:nowrap;font-weight:700;text-transform:uppercase;letter-spacing:.5px;transition:all .12s;font-family:inherit;box-shadow:inset 0 1px 0 rgba(255,140,170,.22),inset 0 -5px 9px rgba(0,0,0,.6),0 2px 0 var(--btn-edge),0 4px 10px rgba(0,0,0,.5),0 0 8px rgba(0,217,255,.18),0 0 14px var(--btn-glow)}
.up button:hover{background:linear-gradient(180deg,#47122a 0%,#20060e 100%);color:#fff;box-shadow:inset 0 1px 0 rgba(255,150,180,.26),inset 0 -5px 9px rgba(0,0,0,.6),0 2px 0 var(--btn-edge),0 4px 12px rgba(0,0,0,.5),0 0 16px var(--btn-glow);transform:translateY(-1px)}
.up button:active{background:linear-gradient(180deg,#ff3d6b 0%,#c0153f 100%);color:#fff;border-color:var(--btn-bright);box-shadow:inset 0 4px 8px rgba(0,0,0,.5),0 1px 2px rgba(0,0,0,.4);transform:translateY(2px)}
.sr2{display:flex;gap:6px;margin-bottom:10px}
.sr2 input{flex:1;padding:9px 12px;border-radius:18px;border:1px solid var(--cy-line-soft);background:rgba(10,13,42,.7);color:var(--tx);font-size:12px;outline:none;font-family:inherit;min-width:0;transition:all .15s}
.sr2 input::placeholder{color:var(--tx3)}
.sr2 input:focus{border-color:var(--mg-line);background:rgba(120,150,255,.06);box-shadow:0 0 0 3px var(--ac-dim),0 0 14px var(--ac-glow)}
.sr2 button{padding:6px 12px!important;border-radius:12px!important;border:1px solid var(--btn-line);background:linear-gradient(180deg,#3a0d1e 0%,#14040c 100%);color:var(--btn-tx);font-size:11px!important;cursor:pointer;font-weight:600;text-transform:uppercase;letter-spacing:.5px;font-family:inherit;transition:all .12s;box-shadow:inset 0 1px 0 rgba(255,140,170,.2),inset 0 -5px 9px rgba(0,0,0,.6),0 2px 0 var(--btn-edge),0 4px 10px rgba(0,0,0,.5),0 0 10px var(--btn-glow)}
.sr2 button:hover{background:linear-gradient(180deg,#47122a 0%,#20060e 100%);color:#fff;box-shadow:inset 0 1px 0 rgba(255,150,180,.24),inset 0 -5px 9px rgba(0,0,0,.6),0 2px 0 var(--btn-edge),0 4px 12px rgba(0,0,0,.5),0 0 14px var(--btn-glow)}
.sr2 button:active{background:linear-gradient(180deg,#ff3d6b 0%,#c0153f 100%);color:#fff;border-color:var(--btn-bright);box-shadow:inset 0 4px 8px rgba(0,0,0,.5),0 1px 2px rgba(0,0,0,.4);transform:translateY(2px)}
.pgb{padding:5px 9px!important;border-radius:10px!important;border:1px solid var(--btn-line);background:linear-gradient(180deg,#3a0d1e 0%,#14040c 100%);color:var(--btn-tx);font-size:11px!important;cursor:pointer;font-weight:600;text-transform:uppercase;letter-spacing:.5px;font-family:inherit;transition:all .12s;box-shadow:inset 0 1px 0 rgba(255,140,170,.2),inset 0 -5px 9px rgba(0,0,0,.6),0 2px 0 var(--btn-edge),0 4px 10px rgba(0,0,0,.5),0 0 10px var(--btn-glow)}
.pgb:hover{color:#fff;border-color:var(--btn-bright);box-shadow:inset 0 1px 0 rgba(255,150,180,.24),inset 0 -5px 9px rgba(0,0,0,.6),0 2px 0 var(--btn-edge),0 4px 12px rgba(0,0,0,.5),0 0 14px var(--btn-glow)}
.pgb:active{background:linear-gradient(180deg,#ff3d6b 0%,#c0153f 100%);color:#fff;border-color:var(--btn-bright);box-shadow:inset 0 4px 8px rgba(0,0,0,.5),0 1px 2px rgba(0,0,0,.4);transform:translateY(2px)}
#dsPgNum{font-size:11px;color:var(--tx3);font-variant-numeric:tabular-nums;padding:0 6px}
.qi{display:flex;align-items:center;gap:10px;padding:8px 10px;border-radius:8px;margin-bottom:4px;transition:background .15s;cursor:default}
.qi:hover{background:rgba(255,255,255,.04)}
.qi .qidx{width:28px;height:28px;border-radius:50%;background:var(--bg-2);color:var(--tx2);font-size:11px;display:flex;align-items:center;justify-content:center;flex-shrink:0;font-weight:700;border:1px solid var(--bdr)}
.qi .qnm{font-size:13px;color:var(--tx2);flex:1;white-space:nowrap;overflow:hidden;text-overflow:ellipsis;font-weight:500}
.qi .qdl{font-size:12px!important;color:#ff4757;cursor:pointer;width:26px!important;height:26px!important;border-radius:8px!important;border:1px solid rgba(255,71,87,.45);background:rgba(255,71,87,.06);display:flex;align-items:center;justify-content:center;transition:all .12s;font-family:inherit;box-shadow:0 0 8px rgba(255,71,87,.2)}
.qi .qdl:hover{background:rgba(255,71,87,.15);color:#ff7a86;border-color:#ff4757;box-shadow:0 0 12px rgba(255,71,87,.45)}
.qi .qdl:active{background:#ff4757;color:#fff;border-color:#ff7a86;box-shadow:0 0 14px rgba(255,71,87,.6);transform:translateY(2px)}
.qi .act{font-size:12px!important;color:#00e5ff;cursor:pointer;width:26px!important;min-width:26px!important;height:26px!important;min-height:0!important;padding:0!important;border-radius:8px!important;display:inline-flex;align-items:center;justify-content:center;border:1px solid rgba(0,229,255,.45);background:rgba(0,229,255,.06);box-shadow:0 0 8px rgba(0,229,255,.22)}
.qi .act:hover{color:#7ef0ff;background:rgba(0,229,255,.14);border-color:#00e5ff;box-shadow:0 0 12px rgba(0,229,255,.5)}
.qi .act:active{background:#00e5ff;color:#00131a;transform:translateY(2px);box-shadow:0 0 14px rgba(0,229,255,.7)}
.qi.on{background:var(--ac-dim)}
.qi.on .qidx{background:var(--ac);color:#0a0c11;border-color:var(--ac);box-shadow:0 0 8px var(--ac-glow)}
.qi.on .qnm{color:var(--tx);font-weight:600}
.eq-bars{display:inline-flex;align-items:flex-end;gap:2px;width:14px;height:14px;margin-left:6px;vertical-align:middle;filter:drop-shadow(0 0 3px var(--ac-glow))}
.eq-bars span{display:inline-block;width:3px;background:linear-gradient(180deg,var(--ac2) 0%,var(--ac) 100%);border-radius:1px;animation:eqB 1s ease-in-out infinite}
.eq-bars span:nth-child(1){height:40%;animation-delay:-.4s}
.eq-bars span:nth-child(2){height:100%;animation-delay:-.2s}
.eq-bars span:nth-child(3){height:60%;animation-delay:0s}
.eq-bars span:nth-child(4){height:80%;animation-delay:-.3s}
@keyframes eqB{0%,100%{transform:scaleY(.3)}50%{transform:scaleY(1)}}
.toast{position:fixed;bottom:80px;left:50%;transform:translateX(-50%) translateY(8px);background:linear-gradient(135deg,rgba(20,23,29,.95) 0%,rgba(10,12,17,.95) 100%);backdrop-filter:blur(12px);-webkit-backdrop-filter:blur(12px);color:var(--tx);padding:10px 20px;border-radius:24px;font-size:12px;font-weight:500;border:1px solid var(--bdr2);box-shadow:0 8px 32px rgba(0,0,0,.5);z-index:999;transition:opacity .25s,transform .25s;opacity:0;pointer-events:none;white-space:nowrap;max-width:90vw}
.toast.sh{opacity:1;transform:translateX(-50%) translateY(0)}
.rot-ov{position:fixed;inset:0;z-index:100000;display:none;flex-direction:column;align-items:center;justify-content:center;gap:14px;background:radial-gradient(130% 130% at 50% 40%,#171c40 0%,#0e1229 50%,#0a0d1f 100%);color:var(--tx);text-align:center;padding:28px}
.rot-ov.on{display:flex}
.rot-ic{font-size:64px;line-height:1;animation:rotHint 1.6s ease-in-out infinite}
.rot-tx{font-size:17px;font-weight:700;color:var(--tx);text-shadow:0 0 8px var(--ac-glow)}
.rot-tx2{font-size:12px;color:var(--tx2);max-width:280px;line-height:1.5}
@keyframes rotHint{0%,100%{transform:rotate(0deg)}50%{transform:rotate(-90deg)}}
.st-grp{display:flex;align-items:center;gap:6px;margin:10px 2px 2px;padding:3px 8px;font-size:11px;font-weight:700;text-transform:uppercase;letter-spacing:.8px;color:var(--ac);border-left:2px solid var(--ac);opacity:.85}
.st-grp::after{content:'';flex:1;height:1px;background:linear-gradient(90deg,rgba(255,23,111,.2),transparent)}
.sec-more{display:block;width:calc(100% - 8px);margin:8px 4px 2px;padding:7px!important;border-radius:10px!important;border:1px dashed var(--btn-line-soft);background:transparent;color:var(--tx2);font-size:11px!important;font-weight:600;text-transform:uppercase;letter-spacing:.6px;cursor:pointer;font-family:inherit;transition:all .12s}
.fld{background:rgba(255,23,111,.04);cursor:pointer}
.fld .ic{color:#00e5ff;text-shadow:0 0 8px rgba(0,229,255,.4)}
.fld .ic.cv img{width:100%;height:100%;object-fit:cover;display:block}
.fld-go{margin-left:auto;color:var(--tx3);font-size:12px;padding-left:6px}
.ctx-menu{position:fixed;z-index:60;min-width:160px;padding:6px;border-radius:10px;border:1px solid var(--btn-line);background:linear-gradient(180deg,rgba(32,10,22,.98) 0%,rgba(12,4,10,.99) 100%);box-shadow:inset 0 1px 0 rgba(255,140,170,.12),0 8px 20px rgba(0,0,0,.6)}
.ctx-menu .cmi{display:block;width:100%;text-align:left;padding:7px 10px!important;border:none!important;border-radius:8px!important;background:transparent;color:var(--tx2);font-size:12px!important;cursor:pointer;font-family:inherit;margin:2px 0!important;white-space:nowrap;touch-action:manipulation;-webkit-tap-highlight-color:transparent}
.ctx-menu .cmi:hover{background:linear-gradient(180deg,#3a0d1e 0%,#1c0610 100%);color:#fff}
@media (hover:none) and (pointer:coarse){.ctx-menu .cmi{font-size:14px!important;padding:12px 14px!important;min-height:44px}}
.it,.qi,.agd-card,.cmi{touch-action:manipulation}
.sec-more:hover{color:#fff;border-color:var(--btn-line);background:rgba(255,140,170,.06)}
.lib-art{display:flex;align-items:center;gap:8px;margin:12px 2px 4px;padding:4px 8px;font-size:11px;font-weight:700;letter-spacing:.4px;color:#fff;border-left:3px solid var(--btn);background:linear-gradient(90deg,rgba(255,61,107,.14),transparent);border-radius:0 8px 8px 0}
.lib-art-cnt{margin-left:auto;font-size:11px;color:var(--btn);background:rgba(255,61,107,.12);border:1px solid var(--btn-line-soft);padding:1px 7px;border-radius:8px;font-variant-numeric:tabular-nums}
.lib-alb{margin:6px 2px 2px;padding:2px 10px;font-size:11px;font-weight:700;text-transform:uppercase;letter-spacing:.8px;color:var(--tx2);opacity:.9}
.list{display:flex;flex-direction:column;gap:2px}
@media(max-width:480px){body{padding:max(4px,env(safe-area-inset-top,4px)) 4px max(4px,env(safe-area-inset-bottom,4px)) 4px}#app{border-radius:12px}.pn{padding:6px 6px 2px}.ab-wrap{width:min(220px,38vh);height:min(220px,38vh)}.meta{margin-top:20px}.ct{gap:4px}.ct button{min-height:38px!important;font-size:16px!important;padding:0 4px!important}.ct .pl{font-size:20px!important}.phdr,.pg-hdr{font-size:16px;gap:8px;padding:8px 10px 6px}.pg-hdr .hd-ic,.pg-hdr .hd-ic2{font-size:20px}.pg-hdr::before{width:9px;height:9px}.vol-ctrl{gap:8px;padding:2px 0}.vol-bar{width:80px}.vol-btn{width:38px!important;height:38px!important;font-size:18px!important}.md{gap:8px}.md button{padding:5px 11px!important;font-size:11px!important}.up{max-width:100%;margin-top:2px}.up input{padding:7px 10px!important;font-size:11px!important}.up button{padding:7px 12px!important;font-size:11px!important}.nb{padding:4px 2px!important}.nb .ni{font-size:18px}.nb span:last-child{font-size:11px;font-weight:600;letter-spacing:.3px}.bn{padding:4px 4px calc(8px + env(safe-area-inset-bottom,0px));gap:3px}.pr{margin-top:0}.pr .pt{font-size:11px;min-width:26px}.viz{height:18px;margin:0 auto}.ti{font-size:13px;margin-bottom:2px}.ar{font-size:11px}.nbwin{gap:3px}}
@media(max-width:360px){.ab-wrap{width:min(170px,32vh);height:min(170px,32vh)}.ct button{min-height:34px;font-size:14px}.ct .pl{font-size:18px}.nb .ni{font-size:16px}.nb span:last-child{font-size:11px}}
@media(min-width:768px){#app{border-radius:0;border:0;box-shadow:inset 2px 0 0 rgba(0,217,255,.85),inset -2px 0 0 rgba(0,217,255,.85),inset 0 0 20px rgba(0,217,255,.08),0 0 0 1px rgba(0,0,0,.6),0 0 22px rgba(0,217,255,.32),0 0 60px rgba(255,22,128,.1),0 0 140px rgba(0,217,255,.06)}#nbPlay{display:none}.ab-wrap{width:min(200px,28vh);height:min(200px,28vh);margin-top:8px}#pnPlay{gap:6px;padding:4px 14px 8px}.meta{margin-top:16px}.pr{margin-top:0}.vol-ctrl{padding:2px 0}}

/* Authoritative player sizes — defeat core.css global button/input chrome
   (button{padding/radius/min-height !important}, [class*="btn"] pills,
   mobile min-height:44px). Scoped under #app so it always wins. */
#app button{width:auto!important;max-width:none!important;margin:0!important;overflow:visible!important;line-height:1.2!important;border-width:1px!important;display:inline-flex;align-items:center;justify-content:center}
#app .it .act{font-size:13px!important;padding:0 6px!important;min-width:28px!important;min-height:0!important;height:28px!important;border-radius:8px!important;box-shadow:none!important}
#app .it .act.addf{font-size:18px!important;width:28px!important;min-width:28px!important;min-height:0!important;height:28px!important;padding:0!important;border-radius:8px!important;box-shadow:none!important;background:var(--bg-1)!important}
#app .it .delf{font-size:12px!important;width:26px!important;min-width:26px!important;min-height:0!important;height:26px!important;padding:0!important;border-radius:8px!important}
#app .ct button{min-height:36px!important;border-radius:10px!important;font-size:18px!important;padding:0 5px!important}
#app .ct .pl{font-size:24px!important}
#app .md button{padding:6px 15px!important;border-radius:11px!important;font-size:11px!important;min-height:0!important}
#app .vol-btn{width:36px!important;min-width:36px!important;height:36px!important;min-height:36px!important;border-radius:50%!important;font-size:17px!important;padding:0!important}
#app .up button{padding:5px 12px!important;border-radius:12px!important;font-size:11px!important;min-height:0!important}
#app .sr2 button{padding:6px 12px!important;border-radius:12px!important;font-size:11px!important;min-height:0!important}
#app .sec-more{padding:7px!important;border-radius:10px!important;font-size:11px!important;min-height:0!important}
#app .pgb{padding:5px 9px!important;border-radius:10px!important;font-size:11px!important;min-height:0!important}
#app .nb{font-size:11px!important;padding:4px 2px!important;border-radius:10px!important;min-height:0!important}
#app .nb span:last-child{white-space:nowrap;overflow:hidden;text-overflow:ellipsis;max-width:100%}
#app .sec-t{font-size:11px!important;padding:8px 4px!important;border-radius:10px!important;min-height:0!important}
#app .qi .qdl{font-size:12px!important;width:26px!important;min-width:26px!important;height:26px!important;min-height:26px!important;border-radius:8px!important}
#app .sr input,#app .sr2 input,#app .up input{min-height:32px!important;font-size:12px!important;width:auto!important;flex:1!important}
#app .up input{font-size:11px!important}
#app .sr input{font-size:13px!important;padding-left:36px!important}

/* Rotating nav window + Agenda styles */
.nbwin{flex:4;display:flex;gap:6px;min-width:0;align-items:stretch}
#nbPlay,#nbArrow{flex:0.75;max-width:74px}
.days{display:flex;gap:4px;margin:4px 0 8px}
.days button{flex:1;padding:6px 0!important;border-radius:8px!important;border:1px solid var(--btn-line-soft);background:linear-gradient(180deg,rgba(32,10,22,.9) 0%,rgba(10,3,8,.98) 100%);color:var(--tx3);font-size:11px!important;font-weight:600;cursor:pointer;font-family:inherit;transition:all .12s;min-height:0!important}
.days button.on{color:var(--ac);border-color:var(--ac);background:var(--ac-dim);box-shadow:0 0 10px var(--ac-glow)}
.agd-card{display:flex;align-items:center;gap:8px;padding:8px 10px;border-radius:10px;margin-bottom:6px;border:1px solid var(--cy-line-soft);background:linear-gradient(180deg,rgba(16,18,54,.8),rgba(8,8,30,.9));cursor:default}
.agd-card.active{border-color:var(--ac);box-shadow:0 0 12px var(--ac-glow)}
.agd-when{font-size:12px;font-weight:700;color:var(--tx);white-space:nowrap}
.agd-sub{font-size:11px;color:var(--tx3);white-space:nowrap}
.agd-src{font-size:11px;color:var(--cy-tx);flex:1;white-space:nowrap;overflow:hidden;text-overflow:ellipsis;text-align:right;padding:0 4px}
.agd-edit{border:1px solid var(--cy-line-soft);border-radius:12px;padding:12px;margin-top:10px;background:linear-gradient(180deg,rgba(10,13,42,.6),rgba(6,6,24,.6))}
.agd-row{display:flex;align-items:center;gap:8px;margin:6px 0}
.agd-row label{font-size:11px;color:var(--tx3);text-transform:uppercase;letter-spacing:.6px;min-width:44px;flex-shrink:0}
.slc{flex:1;padding:8px;border-radius:10px;border:1px solid var(--cy-line-soft);background:rgba(10,13,42,.7);color:var(--tx);font-size:12px;outline:none;font-family:inherit;min-width:0;min-height:34px!important}
.agd-next{font-size:11px;color:var(--tx2);padding:4px 6px 8px;text-align:center}
.agd-btns{display:flex;gap:6px;margin-top:8px}
.agd-time{font-size:14px;color:var(--tx3);flex-shrink:0}
.agd-card .act{font-size:12px!important;color:var(--btn-tx);cursor:pointer;width:28px!important;min-width:28px!important;height:28px!important;min-height:0!important;padding:0!important;border-radius:8px!important;display:inline-flex;align-items:center;justify-content:center;border:1px solid var(--btn-line);background:linear-gradient(180deg,#3a0d1e 0%,#14040c 100%);box-shadow:inset 0 1px 0 rgba(255,140,170,.2),inset 0 -5px 9px rgba(0,0,0,.6),0 2px 0 var(--btn-edge),0 4px 8px rgba(0,0,0,.5),0 0 8px var(--btn-glow);font-family:inherit}
.agd-card .act:hover{color:#fff;background:linear-gradient(180deg,#47122a 0%,#20060e 100%)}
.agd-card .delf{font-size:12px!important;color:#ff4757;cursor:pointer;width:28px!important;min-width:28px!important;height:28px!important;min-height:0!important;padding:0!important;border-radius:8px!important;display:inline-flex;align-items:center;justify-content:center;border:1px solid rgba(255,71,87,.45);background:rgba(255,71,87,.06);box-shadow:0 0 8px rgba(255,71,87,.2);font-family:inherit}
.agd-card .delf:hover{color:#ff7a86;background:rgba(255,71,87,.15);border-color:#ff4757;box-shadow:0 0 12px rgba(255,71,87,.45)}
.agd-card .delf:active{background:#ff4757;color:#fff;box-shadow:0 0 14px rgba(255,71,87,.6)}

</style>

<div id="app">
<div class="pg-hdr"><span class="hd-ic">&#127925;</span> Harmonica Box <span class="hd-ic2">&#127925;</span></div>
<div class="ps">
<div class="pn" id="pnLib">
<div class="sr"><input id="sInp" type="text" placeholder="Search files..." oninput="onSearch()" title="Search radio files"><input id="libSearch" type="text" placeholder="Filter library..." oninput="libFilter()" style="min-width:0;margin-left:4px" title="Filter library by name"><select id="libSort" onchange="libSort()" style="min-width:0;margin-left:4px;font-size:11px;padding:2px 4px;border-radius:6px;border:1px solid var(--bdr2);background:var(--bg);color:var(--tx2)"><option value="">Sort</option><option value="name">Name</option></select></div>
<div class="sec-h" style="margin-top:4px"><h3>Library</h3><span class="count" id="libCount">0</span></div>
<div id="libNoAvail" style="display:none;text-align:center;padding:24px;color:var(--fg2);font-size:13px">&#128190; Insert SD card with music in /library folder</div>
<div id="libList" class="list"></div>
<div id="flList" class="list" style="margin-top:14px"></div>
</div>
<div class="pn" id="pnRad">
<div class="sec-h"><h3>Radios</h3><span class="count" id="stCount">0</span></div>
<div id="stList" class="list"></div>
</div>
<div class="pn" id="pnRec">
<div class="sec-h"><h3>Recent</h3><button class="act" id="recClear" onclick="recClear()" style="display:none;margin-left:auto;font-size:11px;padding:2px 8px;min-height:0;height:22px" title="Clear recent">Clear</button></div>
<div id="recList" class="list"></div>
</div>
<div class="pn" id="pnFav">
<div class="sec-h"><h3>Favorites</h3><span class="count" id="favCount">0</span></div>
<div id="favList" class="list"></div>
</div>
<div class="pn on" id="pnPlay">
<div class="ab-wrap" id="abWrap"><div class="ring"></div><div class="ab" id="ab" onclick="playToggle()"><span class="na" id="artPh">&#127925;</span><img id="artImg" alt="" style="display:none" src="data:image/gif;base64,R0lGODlhAQABAIAAAAAAAP///yH5BAEAAAAALAAAAAABAAEAAAIBRAA7"></div></div>
<div class="meta"><div class="st" id="pbSt"></div><div class="ti" id="pbTi">No music</div><div class="ar" id="pbAr"></div><div class="mt" id="pbMeta"></div></div>
<div class="viz" id="viz"><span></span><span></span><span></span><span></span><span></span><span></span><span></span></div>
<div class="pr"><span class="pt" id="tCur">0:00</span><div class="pbar" id="prTr" onclick="seek(event)"><div class="pf" id="prFl"></div></div><span class="pt" id="tTot"></span></div>
<div class="ct"><button onclick="radioPrev()" title="Previous">&#9198;</button><button id="plBtn" class="pl" onclick="playToggle()" title="Play or pause">&#9654;</button><button onclick="radioStop()" title="Stop">&#9632;</button><button onclick="radioNext()" title="Next">&#9197;</button></div>
<div class="md"><button id="shBtn" onclick="togSh()">Shuffle</button><button id="rpBtn" onclick="togRp()">Repeat</button><button id="slBtn" onclick="togSl()">&#9200; Off</button><button class="eqb on" id="eqBtn" onclick="eqCycle()">Rock</button></div>
<div class="vol-ctrl"><button class="vol-btn" onclick="volDown()" title="Volume down">&#8722;</button><div class="vol-bar" id="volBar" onclick="volTap(event)"><div class="vol-fill" id="volFill"></div></div><span class="vol-val" id="vLbl">30</span><button class="vol-btn" onclick="volUp()" title="Volume up">+</button></div>
<div class="up"><input id="urlInp" type="text" placeholder="http://..." title="Stream URL address"><button onclick="playUrl()">Play</button></div>
</div>
<div class="pn" id="pnPl">
<div class="sec-h"><h3>Playlist</h3><span class="count" id="qCount">0</span></div>
<div class="resume-ctrl">
<button type="button" class="resume-btn" id="resumeToggle" onclick="resumeToggle()" title="Auto-resume after reboot">&#8635; Auto-resume: ON</button>
<button type="button" class="resume-btn" id="resumeTarget" onclick="resumeTargetToggle()" title="Resume the last source or the first playlist item">Resume: Last</button>
</div>
<div id="qList" class="list"></div>
<div style="margin-top:20px"><div class="sec-h"><h3>Playlists</h3></div>
<div class="sr2"><input id="plNInp" type="text" placeholder="Playlist name" title="Playlist name"><button onclick="savePl()">Save</button></div>
<div id="plList" class="list"></div></div>
</div>
<div class="pn" id="pnDisc">
<div class="sec-h"><h3>Discover Radios</h3></div>
<div class="sr"><input id="dsInp" type="text" placeholder="Search stations..." oninput="dsInput()" title="Search radio-browser.info"></div>
<div class="sr2"><select id="dsGenre" onchange="dsFilter()" title="Genre filter"></select><select id="dsCountry" onchange="dsFilter()" title="Country filter"></select></div>
<div id="dsList" class="list" style="margin-top:8px"></div>
<div style="text-align:center;margin-top:8px" id="dsNav"><button class="pgb" onclick="dsPrev()" id="dsPrev" hidden>&larr; Prev</button> <button class="pgb" onclick="dsNext()" id="dsNext" hidden>Next &rarr;</button></div>
</div>
<div class="pn" id="pnAgd">
<div class="sec-h"><h3>Agenda</h3><span class="count" id="agdCount">0</span></div>
<div class="agd-next" id="agdNext"></div>
<div id="agdList" class="list"></div>
<button class="sec-more" onclick="agdNew()">+ Add slot</button>
<div class="agd-edit" id="agdEdit" style="display:none">
<div class="sec-h"><h3 id="agdEditT">Slot</h3></div>
<div class="agd-row"><label>Days</label></div>
<div class="days">
<button type="button" onclick="agdDay(this,0)">Su</button>
<button type="button" onclick="agdDay(this,1)">Mo</button>
<button type="button" onclick="agdDay(this,2)">Tu</button>
<button type="button" onclick="agdDay(this,3)">We</button>
<button type="button" onclick="agdDay(this,4)">Th</button>
<button type="button" onclick="agdDay(this,5)">Fr</button>
<button type="button" onclick="agdDay(this,6)">Sa</button>
</div>
<div class="agd-row"><label>Start</label><select id="agdSh" class="slc"></select><span class="agd-time">:</span><select id="agdSm" class="slc"></select></div>
<div class="agd-row"><label>End</label><select id="agdEh" class="slc"></select><span class="agd-time">:</span><select id="agdEm" class="slc"></select></div>
<div class="agd-row"><label>Play</label><select id="agdType" class="slc" onchange="agdSrcList()"></select></div>
<div class="agd-row"><label>Source</label><select id="agdSrc" class="slc" onchange="agdSrcName()"></select></div>
<div class="agd-row" id="agdUrlRow" style="display:none"><label>URL</label><input id="agdUrlBox" type="text" class="slc" placeholder="http://..." oninput="agdSrcName()"></div>
<div class="agd-row"><label>Name</label><input id="agdName" type="text" class="slc" placeholder="Display name"></div>
<div class="agd-row"><label>Vol</label><div class="vol-bar" style="flex:1" id="agdVolBar" onclick="agdVolTap(event)"><div class="vol-fill" id="agdVolFill"></div></div><span class="vol-val" id="agdVolVal" style="min-width:36px">20</span></div>
<div class="agd-btns"><button class="pgb" onclick="agdSave()">Save</button><button class="pgb" onclick="agdCancel()">Cancel</button><button class="pgb" style="margin-left:auto" onclick="agdDelEdit()">Delete</button></div>
</div>
</div>
<div id="ctxMenu" class="ctx-menu" style="display:none"></div>
<div class="pn" id="pnUpnp">
<div class="sec-h"><h3>UPnP Client</h3><button class="act" id="upnpDisc" onclick="upnpDiscover()" style="font-size:11px;padding:1px 6px;margin-left:6px;min-height:0;height:20px" title="Rediscover servers">&#128257;</button></div>
<div id="upnpSrvList" class="list"></div>
<div id="upnpBrowse" style="display:none">
<div class="sec-h" style="margin-top:8px"><button class="act" id="upnpBack" onclick="upnpNavBack()" style="font-size:11px;padding:1px 8px;min-height:0;height:22px">&#8617; Back</button><span id="upnpPath" style="font-size:11px;color:var(--tx3);margin-left:8px;flex:1;overflow:hidden;text-overflow:ellipsis;white-space:nowrap"></span></div>
<div id="upnpItemList" class="list"></div>
<div style="text-align:center;margin-top:8px" id="upnpNav"><button class="pgb" onclick="upnpPrev()" id="upnpPrevBtn" hidden>&larr; Prev</button> <button class="pgb" onclick="upnpNext()" id="upnpNextBtn" hidden>Next &rarr;</button></div>
</div>
</div>
</div>
<div class="bn">
<button class="nb" id="nbPlay" onclick="sw('Play')" title="Player"><span class="ni">&#9654;</span><span>Play</span></button>
<span id="nbWin" class="nbwin"></span>
<button class="nb" id="nbArrow" onclick="navRot()" title="Rotate pages"><span class="ni">&#10095;</span><span>More</span></button>
</div>
<div class="toast" id="toast"></div>
</div>
<div class="rot-ov" id="rotOv"><div class="rot-ic">&#128241;</div><div class="rot-tx">Please rotate your phone to portrait</div><div class="rot-tx2">This page is always shown vertically. Rotate your device for the best experience.</div></div>

<script>
(function(){
'use strict';
var $=function(i){return document.getElementById(i)};
var P=[],C=-1,IP=false,SH=false,RP=0,ST=null;
// Friendly names for queue entries (QN[url]=display name). Falls back to the
// basename. Populated by every play/add path and upgraded from ID3 metadata.
var QN={};
// Source context of the last manual play: {kind:'st'|'ds'|'re'|'fa'|'up'|'url'|'',idx}
// lets the transport controls jump to the next/previous station or favorite
// when there is no SD/playlist queue to advance through.
var SRC={kind:'',idx:-1};
function T(m){var t=$('toast');if(!t)return;t.textContent=m;t.classList.add('sh');if(ST)clearTimeout(ST);ST=setTimeout(function(){t.classList.remove('sh')},2200)}
function AP(p,q){var a=[];Object.keys(q||{}).forEach(function(k){a.push(encodeURIComponent(k)+'='+encodeURIComponent(q[k]))});return fetch(p+(a.length?'?'+a.join('&'):''),{method:'POST'}).then(function(r){return r.json()})}
function APJ(p,b){return fetch(p,{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(b||{})}).then(function(r){return r.json()})}
function BN(p){return(p||'').lastIndexOf('/')>=0?p.substring(p.lastIndexOf('/')+1):p}
function isSup(u){var l=(u||'').toLowerCase();if(l.indexOf('.mp3')>=0||l.indexOf('.flac')>=0||l.indexOf('.aac')>=0||l.indexOf('.m4a')>=0||l.indexOf('.wav')>=0)return true;return!(l.indexOf('.m3u8')>=0||l.indexOf('.m3u')>=0||l.indexOf('.pls')>=0||l.indexOf('.asx')>=0||l.indexOf('.mpd')>=0||l.indexOf('.hls')>=0||l.indexOf('.ogg')>=0||l.indexOf('.opus')>=0||l.indexOf('.mp4')>=0||l.indexOf('.wma')>=0||l.indexOf('.aiff')>=0||l.indexOf('.aif')>=0||l.indexOf('.ape')>=0)}
function chkSup(u){if(!isSup(u)){T('Unsupported audio format');return false}return true}
// Standard equalizer presets, 5 bands (80 / 400 / 1k / 4k / 12k Hz).
// Curves follow the classic well-known EQs (Winamp/Audacious-style) with enough
// contrast between modes to be clearly audible. Flat is the "off" mode.
var EQP=[[0,0,0,0,0],[6,3,-1,3,5],[-1,3,5,1,2],[4,3,-2,2,5],[6,3,-2,2,4],[3,3,6,1,-1],[8,5,2,0,0],[0,0,2,5,8]];
var EQ_NAMES=['Flat','Rock','Pop','Jazz','Classical','Voice','Bass','Treble'];

var PNL_ALL=['Play','Lib','Rad','Rec','Pl','Disc','Agd','Fav','Upnp'],pIdx=0;
var NAV_DEF=['Lib','Rad','Rec','Pl','Disc','Agd','Fav','Upnp'],NAV_OFF=0,NAV_N=3;
var NAV_ICON={'Play':'&#9654;','Lib':'&#128214;','Rad':'&#127911;','Rec':'&#8635;','Pl':'&#128196;','Disc':'&#127760;','Agd':'&#128197;','Fav':'&#9733;','Upnp':'&#127968;'};
var NAV_LABEL={'Play':'Play','Lib':'Library','Rad':'Radios','Rec':'Recent','Pl':'Playlist','Disc':'Discover','Agd':'Agenda','Fav':'Favorites','Upnp':'UPnP Client'};
function renderNav(){var w=$('nbWin');if(!w)return;var pb=$('nbPlay');if(pb){if(pIdx===0){pb.classList.add('on')}else{pb.classList.remove('on')}}var h='';for(var i=0;i<NAV_N;i++){var name=NAV_DEF[(NAV_OFF+i)%NAV_DEF.length];h+='<button class="nb'+(pIdx===PNL_ALL.indexOf(name)?' on':'')+'" onclick="sw(\''+name+'\')"><span class="ni">'+NAV_ICON[name]+'</span><span>'+NAV_LABEL[name]+'</span></button>'}w.innerHTML=h}
function navRot(){NAV_OFF=(NAV_OFF+NAV_N)%NAV_DEF.length;renderNav();touchActivity()}
window.navRot=navRot;window.renderNav=renderNav;window.touchActivity=touchActivity;
function sw(n){pIdx=PNL_ALL.indexOf(n);if(pIdx<0)pIdx=0;var ps=document.querySelectorAll('.pn');for(var i=0;i<ps.length;i++){if(ps[i].id==='pn'+n){if(!ps[i].classList.contains('on'))ps[i].classList.add('on')}else if(ps[i].classList.contains('on')){ps[i].classList.remove('on')}}renderNav();touchActivity();if(n==='Upnp'&&!UPNP_SRV)upnpLoadServers()}
window.sw=sw;
var IDLE_T=null;
function touchActivity(){if(IDLE_T)clearTimeout(IDLE_T);IDLE_T=setTimeout(function(){sw('Play')},30000)}
document.addEventListener('click',function(){touchActivity()},true);
document.addEventListener('touchstart',function(){touchActivity()},{passive:true});
var sx=0,sy=0;var psEl=document.querySelector('.ps');
if(psEl){psEl.addEventListener('touchstart',function(e){sx=e.touches[0].clientX;sy=e.touches[0].clientY},{passive:true});psEl.addEventListener('touchend',function(e){var dx=e.changedTouches[0].clientX-sx,dy=e.changedTouches[0].clientY-sy;if(Math.abs(dx)>40&&Math.abs(dx)>Math.abs(dy)*1.5){if(dx>0&&pIdx>0)sw(PNL_ALL[pIdx-1]);else if(dx<0&&pIdx<PNL_ALL.length-1)sw(PNL_ALL[pIdx+1])}},{passive:true})}

var SHT=null;
function onSearch(){var q=$('sInp')?$('sInp').value:'';if(SHT)clearTimeout(SHT);if(!q||q.length<2){$('flList').innerHTML=q?'<div class="em">Type to search</div>':'';return}SHT=setTimeout(function(){$('flList').innerHTML='<div class="em">Searching...</div>';fetch('/api/radio/search?q='+encodeURIComponent(q)).then(function(r){return r.json()}).then(function(d){var l=$('flList');if(!l)return;if(!d||!d.success||!Array.isArray(d.results)||!d.results.length){l.innerHTML='<div class="em">No results</div>';return}var h='';for(var i=0;i<d.results.length;i++){var r=d.results[i];h+='<div class="it" data-kind="sr" data-url="'+enc(r.path)+'" data-name="'+enc(r.name||BN(r.path))+'" oncontextmenu="ctxFor(event,this)"><span class="ic">&#127925;</span><span class="nm">'+(r.name||BN(r.path))+'</span><button class="act" onclick="addPlay(\''+encodeURIComponent(r.path)+'\')">+ Add</button></div>'}l.innerHTML=h}).catch(function(){$('flList').innerHTML='<div class=\"em\">Search failed</div>'})},300)}
window.onSearch=onSearch;

function esc(s){return String(s==null?'':s).replace(/&/g,'&amp;').replace(/</g,'&lt;').replace(/>/g,'&gt;').replace(/"/g,'&quot;')}
function enc(s){return encodeURIComponent(s||'')}
function stripExt(n){var i=n.lastIndexOf('.');return i>0?n.substring(0,i):n}
// Folder navigation: the page shows only folders while a sub-folder exists,
// otherwise the music files of the current folder. No tag reads on the ESP32.
var LIB_PATH='';
// Current folder's playable files (in display order) and the current UPnP
// browse page's playable items — used by the player's next/prev arrows to
// navigate within the active source context.
var LIB_FILES=[],UPNP_ITEMS=[];
function loadLib(){LIB_FILES=[];var ls=$('libSearch');if(ls)ls.value='';var lt=$('libSort');if(lt)lt.value='';var l=$('libList');if(!l)return;var ep='/api/radio/library';if(LIB_PATH)ep+='?path='+enc(LIB_PATH);fetch(ep,{cache:'no-store'}).then(function(r){return r.json()}).then(function(d){var cnt=$('libCount');if(cnt)cnt.textContent=String((d&&typeof d.count==='number')?d.count:0);if(!l)return;if(!d||!d.success){l.innerHTML=d&&d.message?('<div class="em">'+esc(d.message)+'</div>'):'<div class="em">Library loading error</div>';return}var fs=Array.isArray(d.folders)?d.folders:[];var arr=Array.isArray(d.items)?d.items:[];var h='';if(LIB_PATH)h+='<div class="it fld" onclick="libUp()" title="Up"><span class="ic">&#8617;</span><span class="nm">.. Up</span></div>';if(fs.length){for(var i=0;i<fs.length;i++){var f=fs[i];var fIc=f.cover?('<img src="/api/radio/library/art?path='+enc(f.cover)+'" onerror="this.parentNode.innerHTML=\'&#128193;\'">'):'&#128193;';h+='<div class="it fld" data-path="'+enc(f.path)+'" data-name="'+enc(f.name)+'" data-folder="1" data-kind="lf" onclick="libEnter(\''+enc(f.path)+'\')" oncontextmenu="ctxFor(event,this)" title="Click to open - hold for options"><span class="ic cv">'+fIc+'</span><span class="nm">'+esc(f.name)+'</span><span class="fld-go">&#9656;</span></div>'}}else{for(var j=0;j<arr.length;j++){var p=arr[j];LIB_FILES[j]=p.path;h+='<div class="it" data-path="'+enc(p.path)+'" data-name="'+enc(p.name)+'" data-idx="'+j+'" data-folder="0" data-kind="ll" oncontextmenu="ctxFor(event,this)"><span class="ic">&#127925;</span><span class="nm">'+esc(stripExt(p.name))+'</span>'+favStarBtn(p.path,p.name,'')+qAddBtn(p.path,p.name)+'<button class="act" onclick="libPlay(\''+enc(p.path)+'\','+j+')">&#9654;</button></div>'}}if(!fs.length&&!arr.length)h+='<div class="em">Empty folder - copy music to /library on the SD card</div>';l.innerHTML=h;libSnap()}).catch(function(){})}
window.loadLib=loadLib;
function libEnter(path){LIB_PATH=decodeURIComponent(path);loadLib()}
function libUp(){if(!LIB_PATH)return;var i=LIB_PATH.lastIndexOf('/');LIB_PATH=i>0?LIB_PATH.substring(0,i):'';loadLib()}
window.libEnter=libEnter;window.libUp=libUp;

// Generic context menu (right-click or long-press) shared by every list in the
// page: Library, Radios, Discover, UPnP, Favorites, Recent, Queue, Playlists,
// Agenda and Search. Rows declare a data-kind + data-* attributes; the menu
// items for a row come from ctxItemsFor(kind,row).
var ctxItems=[];
function ctxShow(x,y,items){
  ctxItems=items||[];
  var m=$('ctxMenu');if(!m)return;
  var h='';
  for(var i=0;i<ctxItems.length;i++){var it=ctxItems[i];h+='<button type="button" class="cmi" onclick="ctxDo('+i+')">'+(it.ic||'')+(it.l||'')+'</button>'}
  m.innerHTML=h;m.style.display='block';m.style.visibility='hidden';
  var w=m.offsetWidth||180,mh=m.offsetHeight||140;
  m.style.visibility='';
  var W=window.innerWidth,H=window.innerHeight;
  if(x<4)x=4;if(x+w>W-4)x=W-w-4;
  if(y<4)y=4;if(y+mh>H-4)y=H-mh-4;
  m.style.left=x+'px';m.style.top=y+'px'
}
function ctxDo(i){var m=$('ctxMenu');if(m)m.style.display='none';var it=ctxItems[i];if(it&&it.fn)it.fn();ctxItems=[]}
function ctxItemsFor(kind,row){
  if(!row)return null;
  var path,name,u,art,mime,idx,s,recs,objId,uuid,items=null;
  if(kind==='lf'){
    path=row.getAttribute('data-path');
    items=[
      {ic:'&#9654; ',l:'Play ordered',fn:function(){libFolderAction(0,decodeURIComponent(path))}},
      {ic:'&#128257; ',l:'Play ordered &#183; repeat',fn:function(){RP=2;AP('/api/radio/repeat',{mode:2}).catch(function(){});updUI();libFolderAction(0,decodeURIComponent(path))}},
      {ic:'&#128257; ',l:'Play random',fn:function(){libFolderAction(1,decodeURIComponent(path))}},
      {ic:'&#128257;&#10069; ',l:'Play random &#183; repeat',fn:function(){RP=2;AP('/api/radio/repeat',{mode:2}).catch(function(){});updUI();libFolderAction(1,decodeURIComponent(path))}},
      {ic:'&#10133; ',l:'Add all to queue',fn:function(){libFolderAction(2,decodeURIComponent(path))}},
      {ic:'&#128194; ',l:'Open',fn:function(){LIB_PATH=decodeURIComponent(path);loadLib()}}
    ]
  }else if(kind==='ll'){
    path=row.getAttribute('data-path');name=row.getAttribute('data-name');
    items=[
      {ic:'&#9654; ',l:'Play',fn:function(){libPlay(path)}},
      {ic:'&#10133; ',l:'Add to queue',fn:function(){qAdd(path,name)}},
      {ic:'&#9733; ',l:'Favorite',fn:function(){favToggle(path,name,'')}}
    ]
  }else if(kind==='st'){
    idx=parseInt(row.getAttribute('data-idx'),10);s=STATIONS[idx];
    if(!s)return null;
    items=[
      {ic:'&#9654; ',l:'Play',fn:function(){playStation(idx)}},
      {ic:'&#10133; ',l:'Add to queue',fn:function(){qAdd(s.u,s.n)}},
      {ic:'&#9733; ',l:'Favorite',fn:function(){favToggle(s.u,s.n,'')}}
    ]
  }else if(kind==='ds'){
    idx=parseInt(row.getAttribute('data-idx'),10);s=DS_RESULTS[idx];
    if(!s)return null;
    items=[
      {ic:'&#9654; ',l:'Play',fn:function(){dsPlay(idx)}},
      {ic:'&#10133; ',l:'Add to queue',fn:function(){qAdd(s.url,s.name)}},
      {ic:'&#9733; ',l:'Favorite',fn:function(){favToggle(s.url,s.name,s.favicon||'')}}
    ]
  }else if(kind==='us'){
    uuid=row.getAttribute('data-uuid');name=row.getAttribute('data-name');
    items=[
      {ic:'&#9654; ',l:'Play ordered',fn:function(){upnpFolderAction(0,decodeURIComponent(uuid),'0',decodeURIComponent(name))}},
      {ic:'&#128257; ',l:'Play ordered &#183; repeat',fn:function(){RP=2;AP('/api/radio/repeat',{mode:2}).catch(function(){});updUI();upnpFolderAction(0,decodeURIComponent(uuid),'0',decodeURIComponent(name))}},
      {ic:'&#128257; ',l:'Play random',fn:function(){upnpFolderAction(1,decodeURIComponent(uuid),'0',decodeURIComponent(name))}},
      {ic:'&#128257;&#10069; ',l:'Play random &#183; repeat',fn:function(){RP=2;AP('/api/radio/repeat',{mode:2}).catch(function(){});updUI();upnpFolderAction(1,decodeURIComponent(uuid),'0',decodeURIComponent(name))}},
      {ic:'&#10133; ',l:'Add all to queue',fn:function(){upnpFolderAction(2,decodeURIComponent(uuid),'0',decodeURIComponent(name))}},
      {ic:'&#128194; ',l:'Browse server',fn:function(){upnpEnter(row.getAttribute('data-uuid'),'0',row.getAttribute('data-name'))}}
    ]
  }else if(kind==='uc'){
    uuid=UPNP_UUID;objId=row.getAttribute('data-id');name=row.getAttribute('data-name');
    items=[
      {ic:'&#9654; ',l:'Play ordered',fn:function(){upnpFolderAction(0,UPNP_UUID,decodeURIComponent(objId),decodeURIComponent(name))}},
      {ic:'&#128257; ',l:'Play ordered &#183; repeat',fn:function(){RP=2;AP('/api/radio/repeat',{mode:2}).catch(function(){});updUI();upnpFolderAction(0,UPNP_UUID,decodeURIComponent(objId),decodeURIComponent(name))}},
      {ic:'&#128257; ',l:'Play random',fn:function(){upnpFolderAction(1,UPNP_UUID,decodeURIComponent(objId),decodeURIComponent(name))}},
      {ic:'&#128257;&#10069; ',l:'Play random &#183; repeat',fn:function(){RP=2;AP('/api/radio/repeat',{mode:2}).catch(function(){});updUI();upnpFolderAction(1,UPNP_UUID,decodeURIComponent(objId),decodeURIComponent(name))}},
      {ic:'&#10133; ',l:'Add all to queue',fn:function(){upnpFolderAction(2,UPNP_UUID,decodeURIComponent(objId),decodeURIComponent(name))}},
      {ic:'&#128194; ',l:'Open',fn:function(){upnpEnterObj(row.getAttribute('data-id'),row.getAttribute('data-name'))}}
    ]
  }else if(kind==='ui'){
    u=row.getAttribute('data-url');
    if(!u)return null;
    name=row.getAttribute('data-name');art=row.getAttribute('data-art');mime=row.getAttribute('data-mime');
    items=[
      {ic:'&#9654; ',l:'Play',fn:function(){upnpPlay(u,name,art,mime)}},
      {ic:'&#10133; ',l:'Add to queue',fn:function(){qAdd(u,name)}},
      {ic:'&#9733; ',l:'Favorite',fn:function(){favToggle(u,name,'')}}
    ]
  }else if(kind==='fa'){
    idx=parseInt(row.getAttribute('data-idx'),10);s=FAVS[idx];
    if(!s)return null;
    items=[
      {ic:'&#9654; ',l:'Play',fn:function(){favPlay(idx)}},
      {ic:'&#10133; ',l:'Add to queue',fn:function(){qAdd(s.url,s.name||'')}},
      {ic:'&#10005; ',l:'Remove',fn:function(){favDel(idx)}}
    ]
  }else if(kind==='re'){
    idx=parseInt(row.getAttribute('data-idx'),10);
    try{recs=JSON.parse(localStorage.getItem(REC_KEY)||'[]')}catch(e){recs=[]}
    s=recs[idx];
    if(!s)return null;
    items=[
      {ic:'&#9654; ',l:'Play',fn:function(){playRecent(idx)}},
      {ic:'&#10133; ',l:'Add to queue',fn:function(){qAdd(s.u,s.n||'')}},
      {ic:'&#10005; ',l:'Remove',fn:function(){delRecent(idx)}}
    ]
  }else if(kind==='qu'){
    idx=parseInt(row.getAttribute('data-idx'),10);
    if(idx<0||idx>=P.length)return null;
    items=[
      {ic:'&#9654; ',l:'Play',fn:function(){qPlay(idx)}},
      {ic:'&#8593; ',l:'Move up',fn:function(){qUp(idx)}},
      {ic:'&#8595; ',l:'Move down',fn:function(){qDown(idx)}},
      {ic:'&#10005; ',l:'Remove',fn:function(){rmQ(idx)}}
    ]
  }else if(kind==='pl'){
    name=row.getAttribute('data-name');
    items=[
      {ic:'&#9654; ',l:'Load',fn:function(){loadPl(name)}},
      {ic:'&#10005; ',l:'Delete',fn:function(){delPl(name)}}
    ]
  }else if(kind==='ag'){
    idx=parseInt(row.getAttribute('data-idx'),10);
    items=[
      {ic:'&#9998; ',l:'Edit',fn:function(){agdEdit(idx)}},
      {ic:'&#10005; ',l:'Delete',fn:function(){agdDel(idx)}}
    ]
  }else if(kind==='sr'){
    path=row.getAttribute('data-url');name=row.getAttribute('data-name');
    items=[
      {ic:'&#9654; ',l:'Play',fn:function(){libPlay(path)}},
      {ic:'&#10133; ',l:'Add to queue',fn:function(){qAdd(path,name)}}
    ]
  }
  return items
}
function ctxFor(e,row){
  if(!row)return false;
  var items=ctxItemsFor(row.getAttribute('data-kind'),row);
  if(!items||!items.length)return false;
  if(e){if(e.preventDefault)e.preventDefault();if(e.stopPropagation)e.stopPropagation()}
  ctxShow(e.clientX,e.clientY,items);
  return false
}
// Long-press (touch) support for any list: hold ~550ms to open the same menu at
// the finger position, then suppress the click that would otherwise follow.
var LP={t:null,x:0,y:0,row:null,supp:false};
function lpClear(){if(LP.t){clearTimeout(LP.t);LP.t=null}LP.row=null}
function lpMoved(e){var t=e.touches&&e.touches[0];if(!t)return false;return Math.abs(t.clientX-LP.x)>12||Math.abs(t.clientY-LP.y)>12}
function attachCtx(listId,rowSel){
  var el=$(listId);if(!el)return;
  el.addEventListener('touchstart',function(e){
    var row=e.target&&e.target.closest?e.target.closest(rowSel):null;
    if(!row){lpClear();return}
    LP.supp=false;LP.row=row;LP.x=e.touches[0].clientX;LP.y=e.touches[0].clientY;
    if(LP.t)clearTimeout(LP.t);
    LP.t=setTimeout(function(){
      if(!LP.row)return;
      var items=ctxItemsFor(LP.row.getAttribute('data-kind'),LP.row);
      if(items&&items.length){LP.supp=true;ctxShow(LP.x,LP.y-24,items)}
      lpClear()
    },550)
  },{passive:true});
  el.addEventListener('touchend',lpClear);
  el.addEventListener('touchmove',function(e){if(lpMoved(e))lpClear()},{passive:true})
}
function libFolderAction(act,folder){fetch('/api/radio/library?path='+enc(folder)+'&queue=1',{cache:'no-store'}).then(function(r){return r.json()}).then(function(d){var arr=Array.isArray(d.items)?d.items:[];if(!arr.length){T('No music in this folder');return}var paths=[];for(var i=0;i<arr.length;i++){paths.push(arr[i].path);QN[arr[i].path]=arr[i].name||BN(arr[i].path)}if(act===1){for(var j=paths.length-1;j>0;j--){var k=Math.floor(Math.random()*(j+1));var t=paths[j];paths[j]=paths[k];paths[k]=t}}SRC={kind:'',idx:-1};if(act===0||act===1){P=paths;C=0;IP=true;updUI();rQ();syncQ(0).catch(function(){});AP('/api/radio/play-sd',{path:paths[0]}).then(function(d){if(d&&d.success){T('Playing folder');$('pbSt').textContent='';pendRecent(stripExt(BN(paths[0])),paths[0])}else{IP=false;updUI();T(d.message||'Play error')}}).catch(function(){IP=false;updUI();T('Failed')})}else{for(var z=0;z<paths.length;z++){if(P.indexOf(paths[z])<0)P.push(paths[z])}if(C<0)C=0;syncQ(C).catch(function(){});rQ();T('Added '+paths.length+' to queue')}}).catch(function(){T('Failed')})}
window.ctxFor=ctxFor;window.ctxShow=ctxShow;window.ctxDo=ctxDo;window.ctxItemsFor=ctxItemsFor;window.lpClear=lpClear;window.attachCtx=attachCtx;window.libFolderAction=libFolderAction;
// Attach context menus to every list container. Rows are matched by selector;
// each row must carry a data-kind (see ctxItemsFor). Attached once at load.
attachCtx('libList','.it');
attachCtx('stList','.it');
attachCtx('recList','.it');
attachCtx('favList','.it');
attachCtx('dsList','.it');
attachCtx('qList','.qi');
attachCtx('plList','.it');
attachCtx('agdList','.agd-card');
attachCtx('upnpSrvList','.it');
attachCtx('upnpItemList','.it');
attachCtx('flList','.it');
// Swallow the click the browser synthesizes right after a long-press release
// (it would otherwise land on whatever sits under the finger - usually a menu
// item). Runs in capture phase so it never reaches the menu buttons.
document.addEventListener('click',function(e){if(LP.supp){e.preventDefault();e.stopPropagation();LP.supp=false}},true);
// Close the menu on any click/contextmenu outside it - but never for the same
// gesture that just opened it (ctxFor stops propagation; LP.supp guards the
// suppressed click that follows a long-press).
document.addEventListener('click',function(e){var m=$('ctxMenu');if(m&&m.style.display==='block'&&!m.contains(e.target)&&!LP.supp)m.style.display='none'});
document.addEventListener('contextmenu',function(e){var m=$('ctxMenu');if(m&&m.style.display==='block'&&!m.contains(e.target)&&!LP.supp)m.style.display='none'});
document.addEventListener('touchstart',function(e){var m=$('ctxMenu');if(m&&m.style.display==='block'&&!m.contains(e.target)&&!LP.supp)m.style.display='none'},{passive:true});

function libPlay(p,idx){p=decodeURIComponent(p);if(!(typeof idx==='number'&&idx>=0)){idx=LIB_FILES.indexOf(p);if(idx<0)idx=-1}IP=true;SRC={kind:'lf',idx:idx};QN[p]=BN(p);AP('/api/radio/play-sd',{path:p}).then(function(d){if(d&&d.success){T('Playing: '+BN(p));$('pbSt').textContent='';pendRecent(BN(p),p);P.push(p);C=P.length-1;rQ();syncQ(C).catch(function(){});updUI()}else{IP=false;T(d.message||'Play error')}}).catch(function(){IP=false;T('Failed')})}
window.libPlay=libPlay;

function addPlay(p){p=decodeURIComponent(p);QN[p]=BN(p);SRC={kind:'',idx:-1};P.push(p);if(C<0)C=P.length-1;syncQ(C).then(function(d){if(!d||!d.success)throw Error('fail');return AP('/api/radio/play-sd',{path:p})}).then(function(d){if(d&&d.success){IP=true;updUI();T('Playing: '+BN(p));$('pbSt').textContent='';rQ();sw('Play');addRecent(BN(p),p)}else T(d.message||'Play error')}).catch(function(){T('Failed')})}
window.addPlay=addPlay;

function playToggle(){if(IP){radioStop();return}if(C>=0&&C<P.length){IP=true;AP('/api/radio/play-sd',{path:P[C]}).then(function(d){if(d&&d.success){updUI()}else IP=false}).catch(function(){IP=false})}else if(P.length)addPlay(P[0])}
window.playToggle=playToggle;

function radioStop(){IP=false;updUI();var tc=$('tCur'),tt=$('tTot'),fl=$('prFl'),bar=$('prTr');if(tc)tc.textContent='0:00';if(tt){tt.textContent='';tt.style.display='none'}if(fl)fl.style.width='0%';if(bar)bar.classList.remove('streaming');setArtMode(false);ART_SRC='';AP('/api/radio/stop',{}).then(function(d){T(d&&d.success?'Stopped':'Stop failed')}).catch(function(){T('Failed')})}
window.radioStop=radioStop;

function radioNext(){
  if(SRC.kind==='st'&&STATIONS.length){playStation((SRC.idx+1)%STATIONS.length);return}
  if(SRC.kind==='ds'&&DS_RESULTS.length){dsPlay((SRC.idx+1)%DS_RESULTS.length);return}
  if(SRC.kind==='re'){var arr=[];try{arr=JSON.parse(localStorage.getItem(REC_KEY)||'[]')}catch(e){}if(arr.length){playRecent((SRC.idx+1)%arr.length);return}}
  if(SRC.kind==='fa'&&FAVS.length){favPlay((SRC.idx+1)%FAVS.length);return}
  if(SRC.kind==='lf'&&LIB_FILES.length){var ni=SRC.idx<0?0:(SRC.idx+1)%LIB_FILES.length;libPlay(LIB_FILES[ni],ni);return}
  if(SRC.kind==='up'&&UPNP_ITEMS.length){var ni=SRC.idx<0?0:(SRC.idx+1)%UPNP_ITEMS.length;var it=UPNP_ITEMS[ni];upnpPlay(it.url,it.title,it.art,it.mime,ni);return}
  if(!P.length){T('Queue is empty');return}AP('/api/radio/next',{}).then(function(d){if(d&&d.success){IP=true;updUI();loadSt()}else T(d.message||'Play error')}).catch(function(){T('Failed')})}
window.radioNext=radioNext;
function radioPrev(){
  if(SRC.kind==='st'&&STATIONS.length){playStation(SRC.idx>0?SRC.idx-1:STATIONS.length-1);return}
  if(SRC.kind==='ds'&&DS_RESULTS.length){dsPlay(SRC.idx>0?SRC.idx-1:DS_RESULTS.length-1);return}
  if(SRC.kind==='re'){var arr=[];try{arr=JSON.parse(localStorage.getItem(REC_KEY)||'[]')}catch(e){}if(arr.length){playRecent(SRC.idx>0?SRC.idx-1:arr.length-1);return}}
  if(SRC.kind==='fa'&&FAVS.length){favPlay(SRC.idx>0?SRC.idx-1:FAVS.length-1);return}
  if(SRC.kind==='lf'&&LIB_FILES.length){var pi=SRC.idx<0?0:(SRC.idx>0?SRC.idx-1:LIB_FILES.length-1);libPlay(LIB_FILES[pi],pi);return}
  if(SRC.kind==='up'&&UPNP_ITEMS.length){var pi=SRC.idx<0?0:(SRC.idx>0?SRC.idx-1:UPNP_ITEMS.length-1);var it=UPNP_ITEMS[pi];upnpPlay(it.url,it.title,it.art,it.mime,pi);return}
  if(!P.length){T('Queue is empty');return}var n=C-1;if(n<0)n=P.length-1;qPlay(n)}
window.radioPrev=radioPrev;

function playUrl(){var u=($('urlInp')||{}).value||'';if(!u){T('Enter URL');return}IP=true;SRC={kind:'url',idx:-1};QN[u]=BN(u);AP('/api/radio/play-url',{url:u,name:BN(u)}).then(function(d){if(d&&d.success){T('Stream active');$('pbTi').textContent='';$('pbAr').textContent='';$('pbSt').textContent=BN(u);rQ();addRecent(BN(u),u);updUI()}else{IP=false;T('Error: '+(d&&d.message?d.message:'fail'))}}).catch(function(){IP=false;T('Failed')})}
window.playUrl=playUrl;

function updUI(){var b=$('plBtn');if(b)b.innerHTML=IP?'&#9208;':'&#9654;';var ab=$('ab');if(ab){if(IP){ab.classList.add('playing')}else{ab.classList.remove('playing')}}var app=$('app');if(app){if(IP){app.classList.add('play');app.classList.remove('offline')}else{app.classList.remove('play');app.classList.add('offline')}}var viz=$('viz');if(viz){if(IP){viz.classList.add('on')}else{viz.classList.remove('on')}}var s=$('shBtn');if(s){if(SH){s.classList.add('on')}else{s.classList.remove('on')}}var r=$('rpBtn');if(r){if(RP>0){r.classList.add('on')}else{r.classList.remove('on')}r.textContent=RP===1?'1':RP===2?'All':'Repeat'}}
window.updUI=updUI;

var VOL_LAST_USER=0;
function setVol(v,t){v=Math.min(100,Math.max(0,Math.round(v)));if(t===false&&Date.now()-VOL_LAST_USER<3000)return;setVol._last=v;var vl=$('vLbl');if(vl)vl.textContent=String(v);var fill=$('volFill');if(fill)fill.style.width=v+'%';if(typeof t==='undefined'||t){VOL_LAST_USER=Date.now();AP('/api/radio/volume',{value:v}).catch(function(){})}}
function volSet(v){v=Math.max(0,Math.min(100,Math.round(v)));setVol(v)}
function volUp(){volSet(Math.min(100,(typeof setVol._last==='number'?setVol._last:30)+5))}
function volDown(){volSet(Math.max(0,(typeof setVol._last==='number'?setVol._last:30)-5))}
function volTap(e){var bar=$('volBar');if(!bar)return;var r=bar.getBoundingClientRect();if(!r.width)return;var x=e.clientX-r.left;volSet(Math.round((x/r.width)*100))}
window.volUp=volUp;window.volDown=volDown;window.volTap=volTap;

function togSh(){SH=!SH;AP('/api/radio/shuffle',{value:SH?'1':'0'}).catch(function(){});updUI()}
window.togSh=togSh;
function togRp(){RP=(RP+1)%3;AP('/api/radio/repeat',{mode:RP}).catch(function(){});updUI()}
window.togRp=togRp;

function eqPreset(i){if(i<0||i>=EQP.length)return;APJ('/api/radio/eq',{gains:EQP[i]}).then(function(d){if(d&&d.success)T('EQ: '+EQ_NAMES[i])}).catch(function(){});var b=$('eqBtn');if(b){b.textContent=EQ_NAMES[i];b.classList.add('on')}}
function eqCycle(){var b=$('eqBtn');var cur=0;for(var i=0;i<EQ_NAMES.length;i++){if(b&&b.textContent===EQ_NAMES[i]){cur=i;break}}eqPreset((cur+1)%EQP.length)}
window.eqPreset=eqPreset;window.eqCycle=eqCycle;window.EQP=EQP;window.EQ_NAMES=EQ_NAMES;

var SL_OPTS=[0,15,30,60,90,120],SL_ACT=false,SL_MIN=0,SL_REM=0;
function slFmt(sec){sec=Math.max(0,Math.ceil(sec/60));if(sec>=60)return Math.floor(sec/60)+'h'+(sec%60?sec%60+'m':'');return sec+'m'}
function slRender(){var b=$('slBtn');if(!b)return;if(SL_ACT&&SL_REM>0){b.textContent='\u23F0 '+slFmt(SL_REM)}else if(SL_ACT&&SL_REM===0&&SL_MIN>0){b.textContent='\u23F0 '+SL_MIN+'m'}else{b.textContent='\u23F0 Off'}}
function slApply(d){var a=!!(d&&d.sleep_active),m=(d&&d.sleep_min)?d.sleep_min:0,r=(d&&typeof d.sleep_remaining==='number')?d.sleep_remaining:0;if(r<0)r=m*60;if(a&&r===0&&m>0)r=m*60;var was=SL_ACT;SL_ACT=a;SL_MIN=m;SL_REM=r;if(was&&!a)T('Sleep timer ended');slRender()}
function togSl(){var cur=(SL_ACT&&SL_MIN>0)?SL_MIN:0;var idx=SL_OPTS.indexOf(cur);if(idx<0)idx=0;var val=SL_OPTS[(idx+1)%SL_OPTS.length];AP('/api/radio/sleep',{minutes:val}).then(function(d){if(d&&d.success){SL_ACT=val>0;SL_MIN=val;SL_REM=val*60;slRender();T(val>0?('Sleep in '+val+' min'):'Sleep off')}else T(d.message||'Error')}).catch(function(){T('Failed')})}
window.togSl=togSl;

function seek(e){var bar=$('prTr');if(!bar)return;var r=bar.getBoundingClientRect();if(!r.width)return;var x=e.clientX-r.left;var pct=Math.max(0,Math.min(1,(x/r.width)));AP('/api/radio/seek',{position:pct}).catch(function(){})}
window.seek=seek;

function togSec(h){var b=h.nextElementSibling;if(!b)return;var open=b.style.display!=='none';b.style.display=open?'none':'';if(!open){h.classList.add('open')}else{h.classList.remove('open')}}
window.togSec=togSec;

var REC_KEY='radio_recent';
function addRecent(name,url){if(!url)return;var arr=[];try{var raw=localStorage.getItem(REC_KEY);if(raw)arr=JSON.parse(raw)}catch(e){}arr=arr.filter(function(r){return r&&r.u!==url});arr.unshift({n:name||url,u:url});if(arr.length>50)arr=arr.slice(0,50);try{localStorage.setItem(REC_KEY,JSON.stringify(arr))}catch(e){}renderRecent()}
function pendRecent(name,url){addRecent(name,url)}
window.addRecent=addRecent;window.pendRecent=pendRecent;

var REC_OPEN=false;
function renderRecent(){var l=$('recList');if(!l)return;var arr=[];try{var raw=localStorage.getItem(REC_KEY);if(raw)arr=JSON.parse(raw)}catch(e){}var cc=$('recClear');if(cc)cc.style.display=arr.length?'inline-flex':'none';if(!arr.length){l.innerHTML='<div class="em">No recent yet</div>';return}var LIM=20,all=arr.length>LIM;var shown=all&&!REC_OPEN?arr.slice(0,LIM):arr;var h='';for(var i=0;i<shown.length;i++){var r=shown[i];h+='<div class="it" data-kind="re" data-idx="'+i+'" oncontextmenu="ctxFor(event,this)"><span class="ic">&#8635;</span><span class="nm">'+r.n+'</span><button class="act" onclick="playRecent('+i+')">&#9654;</button><button class="delf" onclick="delRecent('+i+')">&#10005;</button></div>'}if(all){h+='<button class="sec-more" onclick="recMore()">'+(REC_OPEN?'&#9650; Show less':'&#9660; '+String(arr.length-LIM)+' more')+'</button>'}l.innerHTML=h}
function recMore(){REC_OPEN=!REC_OPEN;renderRecent()}
window.recMore=recMore;
function recClear(){try{localStorage.removeItem(REC_KEY)}catch(e){}REC_OPEN=false;renderRecent();T('Recent cleared')}
window.recClear=recClear;
function delRecent(i){var arr=[];try{arr=JSON.parse(localStorage.getItem(REC_KEY)||'[]')}catch(e){}if(i<0||i>=arr.length)return;arr.splice(i,1);try{localStorage.setItem(REC_KEY,JSON.stringify(arr))}catch(e){}renderRecent();T('Removed from recent')}
window.delRecent=delRecent;
window.renderRecent=renderRecent;

function playRecent(i){var arr=[];try{arr=JSON.parse(localStorage.getItem(REC_KEY)||'[]')}catch(e){}if(!arr[i])return;SRC={kind:'re',idx:i};QN[arr[i].u]=arr[i].n;IP=true;AP('/api/radio/play-url',{url:arr[i].u,name:arr[i].n}).then(function(d){if(d&&d.success){T('Playing: '+arr[i].n);addRecent(arr[i].n,arr[i].u);$('pbSt').textContent=arr[i].n;updUI()}else{IP=false;T(d.message||'Play error')}}).catch(function(){IP=false;T('Failed')})}
window.playRecent=playRecent;

var STATIONS=[{g:'pt',n:'Antena 1',u:'http://radiocast.rtp.pt/antena180a.mp3'},{g:'pt',n:'Antena 2',u:'http://radiocast.rtp.pt/antena280a.mp3'},{g:'pt',n:'Antena 3',u:'http://radiocast.rtp.pt/antena380a.mp3'},{g:'pt',n:'Antena 1 Fado',u:'http://radiocast.rtp.pt/antena1fado80a.mp3'},{g:'pt',n:'Radio Comercial',u:'http://stream-icy.bauermedia.pt/comercial.mp3'},{g:'pt',n:'M80',u:'http://stream-icy.bauermedia.pt/m80.mp3'},{g:'pt',n:'Cidade FM',u:'http://stream-icy.bauermedia.pt/cidade.mp3'},{g:'pt',n:'Smooth FM',u:'http://stream-icy.bauermedia.pt/smooth.mp3'},{g:'pt',n:'TSF',u:'http://directo.tsf.pt/tsfdirecto.mp3'},{g:'pt',n:'Radio Observador',u:'http://195.23.85.126:8455/stream'},{g:'pt',n:'Radio Renascenca',u:'http://22653.live.streamtheworld.com/RADIO_RENASCENCA_SC'},{g:'de',n:'80s80s',u:'http://streams.80s80s.de/web/mp3-192/streams.80s80s.de/'},{g:'de',n:'90s90s',u:'http://streams.90s90s.de/web/mp3-192/streams.90s90s.de/'},{g:'de',n:'80s80s Rock',u:'http://streams.80s80s.de/rock/mp3-192/streams.80s80s.de/'},{g:'de',n:'90s90s Pop',u:'http://streams.90s90s.de/pop/mp3-192/streams.90s90s.de/'},{g:'de',n:'Rock Antenne',u:'http://mp3channels.webradio.rockantenne.de/rockantenne'},{g:'de',n:'Sunshine Live',u:'http://stream.sunshine-live.de/live/mp3-192/stream.sunshine-live.de/'},{g:'de',n:'1LIVE',u:'http://wdr-1live-live.icecast.wdr.de/wdr/1live/live/mp3/128/stream.mp3'}];
function renderStations(){var l=$('stList');if(!l)return;var ct=$('stCount');if(ct)ct.textContent=String(STATIONS.length);var h='',last='';for(var i=0;i<STATIONS.length;i++){var s=STATIONS[i];var g=s.g||'other';if(g!==last){h+='<div class="st-grp">'+(g==='de'?'Germany / DE':'Portugal / PT')+'</div>';last=g}h+='<div class="it" data-kind="st" data-idx="'+i+'" oncontextmenu="ctxFor(event,this)"><span class="ic">&#127911;</span><span class="nm">'+s.n+'</span>'+favStarBtn(s.u,s.n,'')+qAddBtn(s.u,s.n)+'<button class="act" onclick="playStation('+i+')">&#9654;</button></div>'}l.innerHTML=h}
window.renderStations=renderStations;

function playStation(i){var s=STATIONS[i];if(!s)return;SRC={kind:'st',idx:i};QN[s.u]=s.n;IP=true;AP('/api/radio/play-url',{url:s.u,name:s.n}).then(function(d){if(d&&d.success){T('Playing: '+s.n);addRecent(s.n,s.u);$('pbTi').textContent='';$('pbAr').textContent='';$('pbSt').textContent=s.n;rQ();updUI()}else{IP=false;T(d.message||'Play error')}}).catch(function(){IP=false;T('Failed')})}
window.playStation=playStation;

var FAVS=[];
function loadFav(){fetch('/api/radio/favorites',{cache:'no-store'}).then(function(r){return r.json()}).then(function(d){var arr=Array.isArray(d)?d:((d&&Array.isArray(d.items))?d.items:[]);FAVS=arr;var l=$('favList');if(l){var ct=$('favCount');if(ct)ct.textContent=String(arr.length);if(!arr.length){l.innerHTML='<div class="em">No favorites</div>'}else{var h='<div class="list">';for(var i=0;i<arr.length;i++){var f=arr[i];h+='<div class="it" data-kind="fa" data-idx="'+i+'" oncontextmenu="ctxFor(event,this)"><span class="ic">&#9733;</span><span class="nm">'+(f.name||BN(f.url))+'</span><button class="act" onclick="favPlay('+i+')">&#9654;</button><button class="delf" onclick="favDel('+i+')">&#10005;</button></div>'}h+='</div>';l.innerHTML=h}}}).catch(function(){})}
window.loadFav=loadFav;

function favIs(u){for(var i=0;i<FAVS.length;i++){if(FAVS[i].url===u)return true}return false}
function favStar(u){return favIs(u)?'&#9733;':'&#9734;'}
function favStarBtn(u,n,fi){function q(s){return encodeURIComponent(s||'').replace(/'/g,'%27')}return '<button class="act addf'+(favIs(u)?' on':'')+'" onclick="favToggle(\''+q(u)+'\',\''+q(n)+'\',\''+q(fi)+'\')" title="Favorite">'+favStar(u)+'</button>'}

function favToggle(u,n,fi){u=decodeURIComponent(u||'');n=decodeURIComponent(n||'');fi=decodeURIComponent(fi||'');if(!u)return;var idx=-1;for(var i=0;i<FAVS.length;i++){if(FAVS[i].url===u){idx=i;break}}if(idx>=0){AP('/api/radio/favorites/remove',{index:idx}).then(function(d){if(d&&d.success){T('Removed from favorites');loadFav()}}).catch(function(){})}else{AP('/api/radio/favorites/add',{name:n||BN(u),url:u,favicon:fi||''}).then(function(d){if(d&&d.success){T('Added to favorites');loadFav()}else T(d.message||'Error')}).catch(function(){T('Failed')})}}

function qAddBtn(u,n){function q(s){return encodeURIComponent(s||'').replace(/'/g,'%27')}return '<button class="act" onclick="qAdd(\''+q(u)+'\',\''+q(n)+'\')" title="Add to playlist">&#10133;</button>'}
function qAdd(u,n){u=decodeURIComponent(u||'');if(!u)return;QN[u]=n||BN(u);if(P.indexOf(u)>=0){T('Already in playlist');return}P.push(u);if(C<0)C=P.length-1;syncQ(C).catch(function(){});rQ();T('Added to playlist: '+(n||BN(u)))}
window.qAdd=qAdd;
window.favToggle=favToggle;

function favPlay(i){SRC={kind:'fa',idx:i};AP('/api/radio/favorites/play',{index:i}).then(function(d){if(d&&d.success){IP=true;T('Playing favorite');updUI();var f=FAVS[i];if(f){QN[f.url]=f.name||BN(f.url);addRecent(f.name||BN(f.url),f.url);$('pbSt').textContent=f.name||BN(f.url)}}else T(d.message||'Error')}).catch(function(){T('Failed')})}
window.favPlay=favPlay;

function favDel(i){FAVS.splice(i,1);AP('/api/radio/favorites/remove',{index:i}).then(function(d){if(d&&d.success){loadFav();T('Removed from favorites')}else{loadFav();T(d.message||'Error')}}).catch(function(){loadFav();T('Failed')})}
window.favDel=favDel;

function syncQ(i){return APJ('/api/radio/queue',{items:P,index:i})}
function rQ(){var l=$('qList');if(!l)return;var ct=$('qCount');if(ct)ct.textContent=String(P.length);if(!P.length){l.innerHTML='<div class="em">Empty</div>';return}var h='';for(var i=0;i<P.length;i++){var a=i===C?' on':'';var idxHtml=i===C?'<span class="eq-bars"><span></span><span></span><span></span><span></span></span>':(i+1);h+='<div class="qi'+a+'" data-kind="qu" data-idx="'+i+'" oncontextmenu="ctxFor(event,this)"><div class="qidx">'+idxHtml+'</div><span class="qnm">'+esc(QN[P[i]]||BN(P[i]))+'</span><button class="act" onclick="qUp('+i+')">&#8593;</button><button class="act" onclick="qDown('+i+')">&#8595;</button><button class="act" onclick="qPlay('+i+')">&#9654;</button><button class="qdl" onclick="rmQ('+i+')">&#10005;</button></div>'}l.innerHTML=h}
function qUp(i){if(i<=0||i>=P.length)return;var t=P[i];P[i]=P[i-1];P[i-1]=t;if(C===i)C=i-1;else if(C===i-1)C=i;syncQ(C>=0?C:0).catch(function(){});rQ()}
function qDown(i){if(i<0||i>=P.length-1)return;var t=P[i];P[i]=P[i+1];P[i+1]=t;if(C===i)C=i+1;else if(C===i+1)C=i;syncQ(C>=0?C:0).catch(function(){});rQ()}
window.qUp=qUp;window.qDown=qDown;
function qPlay(i){if(i<0||i>=P.length)return;var p=P[i];var isUrl=(p.indexOf('http://')===0||p.indexOf('https://')===0);if(C!==i){C=i;syncQ(i).catch(function(){})}SRC={kind:'',idx:-1};IP=true;updUI();AP(isUrl?'/api/radio/play-url':'/api/radio/play-sd',isUrl?{url:p}:{path:p}).then(function(d){if(d&&d.success){rQ();T('Playing: '+(QN[p]||BN(p)))}else{IP=false;updUI();T(d.message||'Play error')}}).catch(function(){IP=false;updUI();T('Failed')})}
window.qPlay=qPlay;
function rmQ(i){if(i<0||i>=P.length)return;P.splice(i,1);if(C===i){C=-1;if(P.length)C=Math.min(i,P.length-1)}else if(C>i)C--;syncQ(C>=0?C:0).catch(function(){});rQ()}
window.rmQ=rmQ;

function savePl(){var n=($('plNInp')||{}).value||'';if(!n){T('Enter name');return}AP('/api/radio/playlist/save',{name:n}).then(function(d){if(d&&d.success){T('Saved!');$('plNInp').value='';loadPls()}else T(d.message||'Play error')}).catch(function(){T('Failed')})}
window.savePl=savePl;

function loadPls(){fetch('/api/radio/playlists',{cache:'no-store'}).then(function(r){return r.json()}).then(function(d){var l=$('plList');if(!l)return;if(!d||!d.success||!Array.isArray(d.playlists)||!d.playlists.length){l.innerHTML='<div class="em">No playlists</div>';return}var h='';for(var i=0;i<d.playlists.length;i++){var p=d.playlists[i];h+='<div class="it" data-kind="pl" data-name="'+enc(p)+'" oncontextmenu="ctxFor(event,this)"><span class="ic">&#128196;</span><span class="nm">'+p+'</span><button class="act" onclick="loadPl(\''+encodeURIComponent(p)+'\')">&#9654;</button><button class="delf" onclick="delPl(\''+encodeURIComponent(p)+'\')">&#10005;</button></div>'}l.innerHTML=h}).catch(function(){})}
window.loadPls=loadPls;

function loadPl(n){n=decodeURIComponent(n);AP('/api/radio/playlist/load',{name:n}).then(function(d){if(d&&d.success){T('Loaded!');loadQ();sw('Play')}else T(d.message||'Play error')}).catch(function(){T('Failed')})}
window.loadPl=loadPl;

function delPl(n){n=decodeURIComponent(n);AP('/api/radio/playlist/delete',{name:n}).then(function(d){if(d&&d.success){T('Deleted!');loadPls()}}).catch(function(){})}
window.delPl=delPl;

function loadQ(){fetch('/api/radio/queue',{cache:'no-store'}).then(function(r){return r.json()}).then(function(d){if(d&&d.success&&Array.isArray(d.items)){P=d.items.filter(function(p){return typeof p==='string'&&p.length});C=(d.index!==undefined&&d.index>=0&&d.index<P.length)?d.index:-1;rQ();if(P.length)SRC={kind:'',idx:-1}}}).catch(function(){})}
var RESUME_A=true,RESUME_F=false;
function loadResume(){fetch('/api/radio/resume',{cache:'no-store'}).then(function(r){return r.json()}).then(function(d){if(d&&d.success){RESUME_A=!!d.autoResume;RESUME_F=!!d.resumeFirst;renderResume()}}).catch(function(){})}
function renderResume(){
  var t=$('resumeToggle'),g=$('resumeTarget');
  if(t){t.innerHTML=(RESUME_A?'&#8635; Auto-resume: ON':'&#8635; Auto-resume: OFF');t.classList.toggle('on',RESUME_A);t.classList.toggle('off',!RESUME_A)}
  if(g){g.textContent='Resume: '+(RESUME_F?'Playlist':'Last');g.classList.toggle('on',RESUME_F);g.classList.toggle('off',!RESUME_F)}
}
function resumeToggle(){RESUME_A=!RESUME_A;renderResume();saveResume()}
function resumeTargetToggle(){RESUME_F=!RESUME_F;renderResume();saveResume()}
function saveResume(){
  AP('/api/radio/resume',{autoResume:RESUME_A?'1':'0',resumeFirst:RESUME_F?'1':'0'})
    .then(function(d){if(d&&d.success){T('Saved')}else{T(d&&d.message||'Error')}})
    .catch(function(){T('Failed')})
}
window.resumeToggle=resumeToggle;window.resumeTargetToggle=resumeTargetToggle;
window.loadQ=loadQ;

var DS_PAGE=0,DS_RESULTS=[],DS_MORE=false,DS_HAVE=false,DS_SEQ=0,DST=null,DS_LIMIT=25;
var DS_GENRES=['pop','rock','jazz','classical','electronic','hiphop','country','latin','dance','techno','house','soul','indie','ambient','news','talk','sports'];
var DS_COUNTRIES=[['PT','Portugal'],['BR','Brazil'],['US','USA'],['GB','UK'],['DE','Germany'],['FR','France'],['ES','Spain'],['IT','Italy'],['NL','Netherlands'],['SE','Sweden'],['NO','Norway'],['DK','Denmark'],['FI','Finland'],['JP','Japan'],['MX','Mexico'],['AR','Argentina'],['CA','Canada'],['AU','Australia']];
function dsFillSelects(){var g=$('dsGenre');if(g){g.innerHTML='<option value="">All genres</option>';for(var i=0;i<DS_GENRES.length;i++){var opt=document.createElement('option');opt.value=DS_GENRES[i];opt.textContent=DS_GENRES[i].charAt(0).toUpperCase()+DS_GENRES[i].slice(1);g.appendChild(opt)}}var c=$('dsCountry');if(c){c.innerHTML='<option value="">All countries</option>';for(var j=0;j<DS_COUNTRIES.length;j++){var o=document.createElement('option');o.value=DS_COUNTRIES[j][0];o.textContent=DS_COUNTRIES[j][1];c.appendChild(o)}}}
function dsInput(){if(DST)clearTimeout(DST);DS_PAGE=0;DS_RESULTS=[];DS_MORE=false;DS_HAVE=false;DST=setTimeout(function(){dsSearch()},300)}
function dsFilter(){DS_PAGE=0;DS_RESULTS=[];DS_MORE=false;DS_HAVE=false;dsSearch()}
function dsNext(){if(DS_MORE){DS_PAGE++;dsSearch()}}
function dsPrev(){if(DS_PAGE>0){DS_PAGE--;dsSearch()}}
function dsSearch(){var my=++DS_SEQ;var q=$('dsInp')?$('dsInp').value.trim():'';var genre=$('dsGenre')?$('dsGenre').value:'';var cc=$('dsCountry')?$('dsCountry').value:'';var offset=DS_PAGE*DS_LIMIT;var l=$('dsList');if(!l)return;l.innerHTML='<div class="em">Searching...</div>';var params=['limit='+DS_LIMIT];if(q)params.push('q='+encodeURIComponent(q));if(genre)params.push('genre='+encodeURIComponent(genre));if(cc)params.push('countrycode='+encodeURIComponent(cc));if(offset)params.push('offset='+offset);fetch('/api/radio/stations/search?'+params.join('&')).then(function(r){return r.json()}).then(function(d){if(my!==DS_SEQ)return;if(!d||!d.success){l.innerHTML='<div class=\"em\">Discover error</div>';renderDsNav();return}DS_RESULTS=Array.isArray(d.results)?d.results:[];DS_MORE=(d.has_more!==undefined)?!!d.has_more:(DS_RESULTS.length>=DS_LIMIT);DS_HAVE=true;renderDs()}).catch(function(){if(my!==DS_SEQ)return;l.innerHTML='<div class=\"em\">Discover error</div>';renderDsNav()})}
function renderDsNav(){var pr=$('dsPrev'),nx=$('dsNext');if(pr)pr.hidden=DS_PAGE<=0;if(nx)nx.hidden=!DS_MORE}
function renderDs(){var l=$('dsList');if(!l)return;if(!DS_RESULTS.length){l.innerHTML='<div class="em">No results</div>';renderDsNav();return}var h='';for(var i=0;i<DS_RESULTS.length;i++){var s=DS_RESULTS[i];var nm=(s.name||BN(s.url)||'?');var meta=[];if(s.genre)meta.push(s.genre);if(s.countrycode)meta.push(s.countrycode);if(s.bitrate)meta.push(s.bitrate+'k');var sub=meta.join(' · ');var ic=s.favicon?'<img src="'+s.favicon+'" onerror="this.parentNode.innerHTML=\'&#127925;\'">':'&#127925;';h+='<div class="it itds" data-kind="ds" data-idx="'+i+'" oncontextmenu="ctxFor(event,this)"><span class="ic fc">'+ic+'</span><span class="nm"><span class="nm-t">'+nm+'</span>'+(sub?'<span class="nm-s">'+sub+'</span>':'')+'</span>'+favStarBtn(s.url,s.name,s.favicon)+qAddBtn(s.url,s.name)+'<button class="act" onclick="dsPlay('+i+')">&#9654;</button></div>'}l.innerHTML=h;renderDsNav()}
function dsPlay(i){var s=DS_RESULTS[i];if(!s||!s.url)return;if(!chkSup(s.url))return;SRC={kind:'ds',idx:i};QN[s.url]=s.name||BN(s.url);IP=true;updUI();AP('/api/radio/play-url',{url:s.url,favicon:s.favicon||'',name:s.name||BN(s.url)}).then(function(d){if(d&&d.success){T('Playing: '+(s.name||BN(s.url)));pendRecent(s.name||BN(s.url),s.url);$('pbSt').textContent=s.name||BN(s.url)}else{IP=false;updUI();T(d.message||'Play error')}}).catch(function(){IP=false;updUI();T('Failed')})}
window.dsInput=dsInput;window.dsSearch=dsSearch;window.dsFilter=dsFilter;window.dsNext=dsNext;window.dsPrev=dsPrev;window.dsPlay=dsPlay;

// Art priority (vinyl as the LAST resort): embedded/album artwork for SD
// files, otherwise the station favicon/fanart for streams. Any artwork present
// (album OR favicon) replaces the vinyl with a static square (.art-full); only
// when there is nothing at all does the spinning vinyl disc show.
var ART_SRC='';
function setArtMode(show){var img=$('artImg'),ph=$('artPh'),wr=$('abWrap');if(!img)return;img.style.display=show?'block':'none';if(ph)ph.style.display=show?'none':'block';if(wr){wr.classList.toggle('art',show);if(!show)wr.classList.remove('art-full')}}
function setArt(d){var img=$('artImg');if(!img)return;var act=d&&d.active;var fav=act&&d.station_favicon?d.station_favicon:'';var art=act&&d.artwork&&d.artwork.length?1:0;var src=art?('/api/radio/artwork?'+Date.now()):fav;setArtMode(!!src);var wr=$('abWrap');if(wr)wr.classList.toggle('art-full',!!src);if(!src){ART_SRC='';return}if(src!==ART_SRC){ART_SRC=src;img.onerror=function(){ART_SRC='';setArtMode(false)};img.src=src}}
window.setArt=setArt;window.setArtMode=setArtMode;
function fmtTime(sec){if(!sec||sec<0)return'0:00';var m=Math.floor(sec/60);var s=Math.floor(sec%60);return m+':'+(s<10?'0':'')+s}
function updProgress(d){var fl=$('prFl'),tc=$('tCur'),tt=$('tTot'),bar=$('prTr');if(!fl)return;var active=!!(d&&d.active);var el=(d.active_ms||0)/1000;var dur=d&&d.duration_ms?((d.duration_ms||0)/1000):0;if(d.pos_byte!==undefined&&d.size_byte){bar.classList.remove('streaming');fl.style.width=((d.pos_byte/d.size_byte)*100)+'%'}else if(active){bar.classList.add('streaming');fl.style.width='100%'}else{bar.classList.remove('streaming');fl.style.width='0%'}tc.textContent=fmtTime(el);if(tt){if(dur>0){var rem=dur-el;if(rem<0)rem=0;tt.textContent='-'+fmtTime(rem);tt.style.display=''}else{tt.textContent='';tt.style.display='none'}}}
function updLibScan(d){var pn=$('pnLib'),na=$('libNoAvail');if(!pn)return;var avail=!(d&&d.library_available===false);if(!avail){pn.classList.add('no-lib');if(na)na.style.display='block';return}pn.classList.remove('no-lib');if(na)na.style.display='none'}
window.updProgress=updProgress;window.updLibScan=updLibScan;
var _libItems=[];
function libFilter(){var q=$('libSearch');q=q?q.value.trim().toLowerCase():'';var l=$('libList');if(!l||!_libItems.length)return;for(var i=0;i<_libItems.length;i++){var el=_libItems[i];var n=(el.getAttribute('data-name')||'').toLowerCase();el.style.display=(!q||n.indexOf(q)>=0)?'':'none'}}
function libSort(){var s=$('libSort');var by=s?s.value:'';var l=$('libList');if(!l||!by||!_libItems.length)return;var arr=[];for(var i=0;i<_libItems.length;i++)arr.push(_libItems[i]);arr.sort(function(a,b){return (a.getAttribute('data-name')||'').localeCompare(b.getAttribute('data-name')||'')});var frag=document.createDocumentFragment();for(var j=0;j<arr.length;j++)frag.appendChild(arr[j]);l.appendChild(frag);_libItems=arr}
function libSnap(){var l=$('libList');_libItems=l?Array.prototype.slice.call(l.querySelectorAll('.it')):[]}
window.libFilter=libFilter;window.libSort=libSort;window.libSnap=libSnap;
function loadSt(){fetch('/api/radio/status',{cache:'no-store'}).then(function(r){return r.json()}).then(function(d){if(!d||!d.success)return;if(d.volume!==undefined){setVol._last=d.volume;setVol(d.volume,false)}if(d.title)$('pbTi').textContent=d.title;if(d.artist)$('pbAr').textContent=d.artist;if(d.active!==undefined)IP=!!d.active;SH=!!d.shuffle;RP=d.repeat||0;if(d.queue_index!==undefined&&d.queue_index>=0&&d.queue_index<P.length)C=d.queue_index;slApply(d);if(d.station!==undefined){var pbs=$('pbSt');if(pbs)pbs.textContent=d.station}var pm=$('pbMeta');if(pm)pm.textContent=d.stream?'STREAMING':(d.active?'LOCAL FILE':'');updUI();setArt(d);var qnup=false;if(!d.stream&&d.active&&d.title&&C>=0&&C<P.length){var cp=P[C];if(cp.indexOf('http://')!==0&&cp.indexOf('https://')!==0&&d.title!==BN(cp)){var na=(d.artist&&d.artist!=='SD File')?(d.artist+' - '+d.title):d.title;if(na!==QN[cp]){QN[cp]=na;qnup=true}}}if(qnup)rQ();if(d.eq_gains&&d.eq_gains.length){var eqArr=d.eq_gains;var flat=eqArr.every(function(g){return g===0});var matched=flat?0:-1;if(!flat){for(var ei=0;ei<EQP.length;ei++){var eq=EQP[ei];var m=true;for(var ej=0;ej<eqArr.length;ej++){if(eqArr[ej]!==eq[ej]){m=false;break}}if(m){matched=ei;break}}}var b=$('eqBtn');if(b&&matched>=0){b.textContent=EQ_NAMES[matched];b.classList.add('on')}}updProgress(d);updLibScan(d)}).catch(function(){})}
window.loadSt=loadSt;

/* ---- Agenda (weekly schedule) ---- */
var AGD=[],AGD_DAYN=['Su','Mo','Tu','We','Th','Fr','Sa'];
var AGD_CUR='',AGD_DAYS=0,AGD_SRC_PICK='';
function agdp(h){return h<10?'0'+h:String(h)}
function agdT(e){return e?e.value:''}
function agdFillTime(sel){var el=$(sel);if(!el||el.options.length)return;var n=(sel==='agdSm'||sel==='agdEm')?60:24;var h='';for(var i=0;i<n;i++)h+='<option value="'+i+'">'+agdp(i)+'</option>';el.innerHTML=h}
function agdBind(){agdFillTime('agdSh');agdFillTime('agdSm');agdFillTime('agdEh');agdFillTime('agdEm')}
window.agdBind=agdBind;
function agdLoad(){fetch('/api/radio/schedule',{cache:'no-store'}).then(function(r){return r.json()}).then(function(d){AGD=(d&&Array.isArray(d.slots))?d.slots:[];renderAgd()}).catch(function(){var l=$('agdList');if(l)l.innerHTML='<div class="em">Agenda error</div>'})}
window.agdLoad=agdLoad;
function renderAgd(){var l=$('agdList');if(!l)return;var ct=$('agdCount');if(ct)ct.textContent=String(AGD.length);var nx=$('agdNext');if(nx){var nt=agdNextText();nx.textContent=nt?('Next: '+nt):''}if(!AGD.length){l.innerHTML='<div class="em">No scheduled slots</div>';return}var h='';for(var i=0;i<AGD.length;i++){var s=AGD[i];var days='';for(var b=0;b<7;b++){if(s.days&(1<<b))days+=(days?' ':'')+AGD_DAYN[b]}var when=agdp(s.sh)+':'+agdp(s.sm)+' \u2013 '+agdp(s.eh)+':'+agdp(s.em);var nm=s.name||s.src;h+='<div class="agd-card'+(AGD_CUR===s.id?' active':'')+'" data-kind="ag" data-idx="'+i+'" oncontextmenu="ctxFor(event,this)"><span class="agd-when">'+when+'</span><span class="agd-sub">'+days+'</span><span class="agd-src">'+esc(nm)+'</span><button class="act" onclick="agdEdit('+i+')" title="Edit">&#9998;</button><button class="delf" onclick="agdDel('+i+')" title="Delete">&#10005;</button></div>'}l.innerHTML=h}
window.renderAgd=renderAgd;
function agdNextText(){var now=new Date();var wday=now.getDay();var m=now.getHours()*60+now.getMinutes();var best=null;for(var i=0;i<AGD.length;i++){var s=AGD[i];if(!s||!s.days||s.enabled===false)continue;var st=s.sh*60+s.sm;for(var d=0;d<7;d++){var wd=(wday+d)%7;if(!(s.days&(1<<wd)))continue;if(d===0&&st<=m)break;var mm=d*1440+st-m;if(best===null||mm<best.mm)best={mm:mm,s:s,wd:wd};break}}if(!best)return '';var hm=agdp(best.s.sh)+':'+agdp(best.s.sm);var when;if(best.mm>=1440)when=Math.floor(best.mm/1440)+'d '+(best.mm%1440>=60?Math.floor((best.mm%1440)/60)+'h':'');else if(best.mm>=60)when=Math.floor(best.mm/60)+'h'+(best.mm%60?(' '+(best.mm%60)+'m'):'');else when=best.mm+'m';return AGD_DAYN[best.wd]+' '+hm+' \u00b7 '+(best.s.name||best.s.src)+' (in '+when+')'}
function agdOpen(s){var edit=$('agdEdit');if(!edit)return;AGD_DAYS=s?(s.days||0):0;AGD_SRC_PICK=s?(s.src||''):'';var tt=$('agdEditT');if(tt)tt.textContent=s?'Edit slot':'New slot';var days=edit.querySelectorAll('.days button');for(var i=0;i<days.length;i++){if(AGD_DAYS&(1<<i)){days[i].classList.add('on')}else{days[i].classList.remove('on')}}var sel=$('agdType');if(sel){sel.innerHTML='<option value="url">Station / URL</option><option value="folder">Folder</option><option value="playlist">Playlist</option>';sel.value=s?(s.type||'url'):'url'}$('agdSh').value=s?String(s.sh):'7';$('agdSm').value=s?String(s.sm):'0';$('agdEh').value=s?String(s.eh):'9';$('agdEm').value=s?String(s.em):'0';$('agdName').value=s?(s.name||''):'';var v=s?((s.vol===undefined)?20:s.vol):20;agdVolSet(v);edit.style.display='block';agdSrcList()}
function agdNew(){AGD_CUR='';agdOpen(null)}
window.agdNew=agdNew;
function agdEdit(i){var s=AGD[i];if(!s)return;AGD_CUR=s.id;agdOpen(s)}
window.agdEdit=agdEdit;
function agdDay(btn,b){AGD_DAYS^=1<<b;if(AGD_DAYS&(1<<b)){btn.classList.add('on')}else{btn.classList.remove('on')}}
window.agdDay=agdDay;
function agdSrcList(){var sel=$('agdSrc');if(!sel)return;var type=agdT($('agdType'));var pick=AGD_SRC_PICK||'';AGD_SRC_PICK='';var urlRow=$('agdUrlRow');if(type==='folder'){agdSrcFolders(sel,pick)}else if(type==='playlist'){agdSrcPls(sel,pick)}else{var h='';for(var i=0;i<STATIONS.length;i++)h+='<option value="'+esc(STATIONS[i].u)+'">Station: '+esc(STATIONS[i].n)+'</option>';for(var j=0;j<FAVS.length;j++){if(FAVS[j]&&FAVS[j].url)h+='<option value="'+esc(FAVS[j].url)+'">Favorite: '+esc(FAVS[j].name||BN(FAVS[j].url))+'</option>'}h+='<option value="__custom">Custom URL...</option>';sel.innerHTML=h;var found=false;for(var k=0;k<sel.options.length;k++){if(sel.options[k].value===pick){sel.selectedIndex=k;found=true;break}}if(found){if(urlRow)urlRow.style.display='none'}else{sel.value='__custom';if(urlRow){urlRow.style.display='';var box=$('agdUrlBox');if(box)box.value=pick}agdSrcName()}}}
window.agdSrcList=agdSrcList;
function agdSrcFill(sel,pick){if(!pick)return;for(var i=0;i<sel.options.length;i++){if(sel.options[i].value===pick){sel.selectedIndex=i;return}}}
function agdSrcFolders(sel,pick){sel.innerHTML='<option value="">Loading...</option>';fetch('/api/radio/library',{cache:'no-store'}).then(function(r){return r.json()}).then(function(d){var fs=Array.isArray(d.folders)?d.folders:[];var h='';for(var i=0;i<fs.length;i++)h+='<option value="'+esc(fs[i].path)+'">'+esc(fs[i].name)+'</option>';sel.innerHTML=h||'<option value="">No folders</option>';agdSrcFill(sel,pick)}).catch(function(){sel.innerHTML='<option value="">Error</option>'})}
function agdSrcPls(sel,pick){sel.innerHTML='<option value="">Loading...</option>';fetch('/api/radio/playlists',{cache:'no-store'}).then(function(r){return r.json()}).then(function(d){var ps=(d&&Array.isArray(d.playlists))?d.playlists:[];var h='';for(var i=0;i<ps.length;i++)h+='<option value="'+esc(ps[i])+'">'+esc(ps[i])+'</option>';sel.innerHTML=h||'<option value="">No playlists</option>';agdSrcFill(sel,pick)}).catch(function(){sel.innerHTML='<option value="">Error</option>'})}
function agdSrcName(){var type=agdT($('agdType'));var nm=$('agdName');var src=$('agdSrc');var box=$('agdUrlBox');var urlRow=$('agdUrlRow');if(!nm)return;if(type==='url'&&urlRow&&src&&src.value==='__custom'){urlRow.style.display='';if(!nm.value.trim()&&box)nm.value=BN(box.value)}else{if(urlRow)urlRow.style.display='none';if(!nm.value.trim()&&src&&src.selectedIndex>=0&&src.options[src.selectedIndex]){var t=src.options[src.selectedIndex].textContent||'';var p=t.indexOf(': ');if(p>=0)t=t.substring(p+2);nm.value=t}}}
window.agdSrcName=agdSrcName;
function agdVolSet(v){v=Math.max(0,Math.min(100,Math.round(v)));var f=$('agdVolFill'),vv=$('agdVolVal');if(f)f.style.width=v+'%';if(vv)vv.textContent=String(v)}
function agdVolTap(e){var bar=$('agdVolBar');if(!bar)return;var r=bar.getBoundingClientRect();if(!r.width)return;var x=e.clientX-r.left;agdVolSet(Math.round((x/r.width)*100))}
window.agdVolTap=agdVolTap;
function agdSave(){if(!AGD_DAYS){T('Pick at least one day');return}var type=agdT($('agdType'));var src=$('agdSrc')?$('agdSrc').value:'';var urlRow=$('agdUrlRow');if(type==='url'&&urlRow&&src==='__custom'){src=($('agdUrlBox')||{}).value||''}src=String(src||'').trim();if(!src){T('Pick a source');return}var name=String(($('agdName')||{}).value||'').trim();var slot={id:AGD_CUR,days:AGD_DAYS,sh:parseInt(agdT($('agdSh')),10)||0,sm:parseInt(agdT($('agdSm')),10)||0,eh:parseInt(agdT($('agdEh')),10)||0,em:parseInt(agdT($('agdEm')),10)||0,type:type,src:src,name:name,vol:parseInt(($('agdVolVal')||{}).textContent,10)||0,enabled:true};var body='{"slots":['+JSON.stringify(slot)+']}';fetch('/api/radio/schedule',{method:'POST',headers:{'Content-Type':'text/plain; charset=utf-8'},body:body}).then(function(r){return r.json()}).then(function(d){if(d&&d.success){T('Schedule saved');agdClose();agdLoad()}else T((d&&d.message)||'Error')}).catch(function(){T('Failed')})}
window.agdSave=agdSave;
function agdClose(){var e=$('agdEdit');if(e)e.style.display='none';AGD_CUR='';AGD_DAYS=0;AGD_SRC_PICK=''}
function agdCancel(){agdClose();T('Cancelled')}
window.agdCancel=agdCancel;
function agdDelEdit(){if(!AGD_CUR){agdClose();return}agdDeleteId(AGD_CUR)}
window.agdDelEdit=agdDelEdit;
function agdDel(i){var s=AGD[i];if(s)agdDeleteId(s.id)}
window.agdDel=agdDel;
function agdDeleteId(id){var next=[];for(var i=0;i<AGD.length;i++){if(AGD[i].id!==id)next.push(AGD[i])}var body='{"slots":'+JSON.stringify(next)+'}';fetch('/api/radio/schedule',{method:'POST',headers:{'Content-Type':'text/plain; charset=utf-8'},body:body}).then(function(r){return r.json()}).then(function(d){if(d&&d.success){T('Slot removed');agdClose();agdLoad()}else T((d&&d.message)||'Error')}).catch(function(){T('Failed')})}
window.agdDeleteId=agdDeleteId;

// ── UPnP / DLNA client ────────────────────────────────────────────────────────
var UPNP_SRV=null,UPNP_UUID='',UPNP_STACK=[],UPNP_START=0,UPNP_TOTAL=0,UPNP_PAGE=20;
function upnpDiscover(){
  var b=$('upnpDisc');if(b)b.textContent='...';
  fetch('/api/radio/upnp/discover',{method:'POST'}).then(function(){setTimeout(upnpLoadServers,3500)}).catch(function(){T('UPnP discover failed')})
}
function upnpLoadServers(){
  fetch('/api/radio/upnp/servers',{cache:'no-store'}).then(function(r){return r.json()}).then(function(d){
    var b=$('upnpDisc');if(b)b.textContent='\u21BB';
    var l=$('upnpSrvList'),br=$('upnpBrowse');if(!l)return;
    if(br)br.style.display='none';
    UPNP_SRV=d&&Array.isArray(d.servers)?d.servers:[];
    if(!UPNP_SRV.length){l.innerHTML='<div class="em">No UPnP servers found \u2014 tap \u21BB to scan</div>';return}
    var h='';
    for(var i=0;i<UPNP_SRV.length;i++){
      var s=UPNP_SRV[i];
      h+='<div class="it" data-kind="us" data-uuid="'+encodeURIComponent(s.uuid)+'" data-name="'+esc(s.name||s.uuid)+'" oncontextmenu="ctxFor(event,this)" onclick="upnpEnter(\''+encodeURIComponent(s.uuid)+'\',\'0\',\''+esc(s.name||s.uuid)+'\')">';
      h+='<span class="ic">&#127968;</span><span class="nm">'+esc(s.name||s.uuid)+'</span>';
      h+='<span class="fld-go">&#9656;</span></div>';
    }
    l.innerHTML=h;
  }).catch(function(){T('UPnP load failed')})
}
function upnpEnter(uuid,objId,label){
  uuid=decodeURIComponent(uuid);
  UPNP_UUID=uuid;
  UPNP_STACK=[{obj:objId,label:label,start:0}];
  UPNP_START=0;
  upnpBrowse(objId,0);
}
function upnpNavBack(){
  if(UPNP_STACK.length<=1){UPNP_STACK=[];var br=$('upnpBrowse');if(br)br.style.display='none';return}
  UPNP_STACK.pop();
  var top=UPNP_STACK[UPNP_STACK.length-1];
  UPNP_START=top.start||0;
  upnpBrowse(top.obj,UPNP_START);
}
function upnpNext(){
  UPNP_START+=UPNP_PAGE;
  var top=UPNP_STACK[UPNP_STACK.length-1];
  if(top)top.start=UPNP_START;
  upnpBrowse(top?top.obj:'0',UPNP_START);
}
function upnpPrev(){
  UPNP_START=Math.max(0,UPNP_START-UPNP_PAGE);
  var top=UPNP_STACK[UPNP_STACK.length-1];
  if(top)top.start=UPNP_START;
  upnpBrowse(top?top.obj:'0',UPNP_START);
}
function upnpBrowse(objId,start){
  var l=$('upnpItemList'),br=$('upnpBrowse'),pp=$('upnpPath');
  if(!l)return;
  if(br)br.style.display='';
  l.innerHTML='<div class="em">Loading...</div>';
  var path=UPNP_STACK.map(function(s){return s.label}).join(' / ');
  if(pp)pp.textContent=path;
  var url='/api/radio/upnp/browse?server='+encodeURIComponent(UPNP_UUID)+'&object='+encodeURIComponent(objId)+'&start='+start+'&count='+UPNP_PAGE;
  fetch(url,{cache:'no-store'}).then(function(r){return r.json()}).then(function(d){
    if(!d||!d.success){l.innerHTML='<div class="em">'+(d&&d.message?esc(d.message):'Browse error')+'</div>';return}
    UPNP_TOTAL=d.total||0;
    var items=Array.isArray(d.items)?d.items:[];
    UPNP_ITEMS=[];
    if(!items.length){l.innerHTML='<div class="em">Empty</div>';upnpRenderNav(d);return}
    var h='';
    for(var i=0;i<items.length;i++){
      var it=items[i];
      if(it.is_container){
        var cIc=it.art?('<img src="'+esc(it.art)+'" onerror="this.parentNode.innerHTML=\'&#128193;\'">'):'&#128193;';
        h+='<div class="it fld" data-kind="uc" data-id="'+encodeURIComponent(it.id)+'" data-name="'+esc(it.title)+'" oncontextmenu="ctxFor(event,this)" onclick="upnpEnterObj(\''+encodeURIComponent(it.id)+'\',\''+esc(it.title)+'\')">';
        h+='<span class="ic cv">'+cIc+'</span>';
        h+='<span class="nm">'+esc(it.title)+(it.child_count?(' <span style="font-size:11px;color:var(--tx3)">('+it.child_count+')</span>'):'')+'</span>';
        h+='<span class="fld-go">&#9656;</span></div>';
      } else {
        var sub=[];
        if(it.artist)sub.push(esc(it.artist));
        if(it.album)sub.push(esc(it.album));
        if(it.duration)sub.push(esc(it.duration));
        var art=it.art?('<img src="'+esc(it.art)+'" onerror="this.parentNode.innerHTML=\'&#127925;\'">'):'&#127925;';
        // playable===false = only unsupported formats on the server (no
        // decodable original, no transcoded copy) → show dimmed, no buttons.
        var ok=it.playable!==false;
        if(ok&&it.url)UPNP_ITEMS.push({url:it.url,title:it.title,art:it.art||'',mime:it.mime||''});
        h+='<div class="it itds" data-kind="ui" data-url="'+((ok&&it.url)?encodeURIComponent(it.url):'')+'" data-name="'+encodeURIComponent(it.title)+'" data-art="'+encodeURIComponent(it.art||'')+'" data-mime="'+encodeURIComponent(it.mime||'')+'"'+(ok?'':' style="opacity:.4"')+' oncontextmenu="ctxFor(event,this)">';
        h+='<span class="ic fc">'+art+'</span>';
        h+='<span class="nm"><span class="nm-t">'+esc(it.title)+'</span>'+(sub.length?'<span class="nm-s">'+sub.join(' \u00b7 ')+'</span>':'')+'</span>';
        if(ok&&it.url){
          h+=favStarBtn(it.url,it.title,'');
          h+=qAddBtn(it.url,it.title);
          h+='<button class="act" onclick="upnpPlay(\''+encodeURIComponent(it.url)+'\',\''+encodeURIComponent(it.title)+'\',\''+encodeURIComponent(it.art||'')+'\',\''+encodeURIComponent(it.mime||'')+'\','+(UPNP_ITEMS.length-1)+')" title="Play">&#9654;</button>';
        }
        h+='</div>';
      }
    }
    l.innerHTML=h;
    upnpRenderNav(d);
  }).catch(function(){l.innerHTML='<div class="em">Browse failed</div>'})
}
function upnpEnterObj(id,label){
  id=decodeURIComponent(id);
  UPNP_STACK.push({obj:id,label:label,start:0});
  UPNP_START=0;
  upnpBrowse(id,0);
}
function upnpRenderNav(d){
  var pr=$('upnpPrevBtn'),nx=$('upnpNextBtn');
  if(pr)pr.hidden=UPNP_START<=0;
  if(nx)nx.hidden=!(d&&d.has_more);
}
// Recursive collector: walks a UPnP container (paging through the browse
// endpoint) and gathers every playable item URL. Sub-containers are recursed
// into (depth/visited/count caps guard against loops and huge libraries).
var UPNP_COLLECT_MAX=2000,UPNP_COLLECT_DEPTH=8;
function upnpCollect(uuid,objId,cb){
  var out=[],seenU={},seenC={},stack=[{id:objId||'0',depth:0}],active=0,fail=false,done=false;
  function browse(id,depth,start,onDone){
    fetch('/api/radio/upnp/browse?server='+encodeURIComponent(uuid)+'&object='+encodeURIComponent(id)+'&start='+start+'&count=100',{cache:'no-store'})
      .then(function(r){return r.json()})
      .then(function(d){
        if(!d||!d.success){fail=true;onDone();return}
        var items=Array.isArray(d.items)?d.items:[];
        for(var i=0;i<items.length;i++){
          var it=items[i];
          if(out.length>=UPNP_COLLECT_MAX)break;
          if(it.is_container){
            if(depth+1<UPNP_COLLECT_DEPTH&&!seenC[it.id])stack.push({id:it.id,depth:depth+1})
          }else if(it.playable!==false&&it.url&&!seenU[it.url]){
            seenU[it.url]=1;out.push(it.url)
          }
        }
        if(out.length<UPNP_COLLECT_MAX&&(start+(d.returned||items.length))<(d.total||0)){
          browse(id,depth,start+(d.returned||items.length),onDone)
        }else onDone();
      })
      .catch(function(){fail=true;onDone()})
  }
  function pump(){
    if(done)return;
    while(active<3&&stack.length){
      var n=stack.pop();
      if(seenC[n.id])continue;
      seenC[n.id]=1;active++;
      browse(n.id,n.depth,0,function(){active--;pump()})
    }
    if(active===0&&!stack.length){done=true;cb(fail?null:out)}
  }
  pump()
}
// Container-level actions for UPnP servers/albums, mirroring the local-library
// folder menu: 0=play ordered, 1=play random, 2=add all to queue. Repeat is set
// by the menu item before calling (same as libFolderAction).
function upnpFolderAction(act,uuid,objId,name){
  T('Gathering tracks...');
  upnpCollect(uuid,objId,function(urls){
    if(!urls||!urls.length){T('No playable music in this container');return}
    if(act===1){for(var j=urls.length-1;j>0;j--){var k=Math.floor(Math.random()*(j+1));var t=urls[j];urls[j]=urls[k];urls[k]=t}}
    if(act===0||act===1){
      SRC={kind:'',idx:-1};
      P=urls;C=0;IP=true;updUI();rQ();
      syncQ(0).catch(function(){});
      AP('/api/radio/play-url',{url:urls[0],name:name||BN(urls[0])}).then(function(d){
        if(d&&d.success){T('Playing container ('+urls.length+')');$('pbSt').textContent=name||BN(urls[0]);pendRecent(name||BN(urls[0]),urls[0])}
        else{IP=false;updUI();T(d.message||'Play error')}
      }).catch(function(){IP=false;updUI();T('Failed')})
    }else{
      SRC={kind:'',idx:-1};
      var added=0;
      for(var z=0;z<urls.length;z++){if(P.indexOf(urls[z])<0){P.push(urls[z]);added++}}
      if(C<0)C=0;
      syncQ(C>=0?C:0).catch(function(){});
      rQ();
      T('Added '+added+' to queue')
    }
  })
}
function upnpPlay(url,name,art,mime,idx){
  url=decodeURIComponent(url||'');name=decodeURIComponent(name||'');art=decodeURIComponent(art||'');mime=decodeURIComponent(mime||'');
  if(!url){T('No stream URL');return}
  if(!(typeof idx==='number'&&idx>=0)){
    idx=-1;
    for(var k=0;k<UPNP_ITEMS.length;k++){if(UPNP_ITEMS[k].url===url){idx=k;break}}
  }
  SRC={kind:'up',idx:idx};QN[url]=name;
  IP=true;updUI();
  var body='url='+encodeURIComponent(url)+'&name='+encodeURIComponent(name)+'&favicon='+encodeURIComponent(art);
  if(mime)body+='&mime='+encodeURIComponent(mime);
  fetch('/api/radio/play-url',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},
    body:body}).then(function(r){return r.json()}).then(function(d){
    if(d&&d.success){T('Playing: '+name);addRecent(name,url);$('pbSt').textContent=name;sw('Play')}
    else{IP=false;updUI();T(d&&d.message?d.message:'Play error')}
  }).catch(function(){IP=false;updUI();T('Failed')})
}
window.upnpDiscover=upnpDiscover;window.upnpLoadServers=upnpLoadServers;
window.upnpEnter=upnpEnter;window.upnpEnterObj=upnpEnterObj;
window.upnpNavBack=upnpNavBack;window.upnpNext=upnpNext;window.upnpPrev=upnpPrev;
window.upnpCollect=upnpCollect;window.upnpFolderAction=upnpFolderAction;
window.upnpPlay=upnpPlay;

renderNav();
sw('Play');
dsFillSelects();renderStations();renderRecent();loadQ();loadPls();loadFav();loadLib();loadResume();loadSt();agdBind();agdLoad();
setInterval(function(){loadSt()},5000);
function fh(){var a=$('app');if(a)a.style.height=window.innerHeight+'px'}
fh();window.addEventListener('resize',fh);

// Smartphone only: this page is always shown in portrait. In landscape, a
// rotation lock is requested (best effort) and an overlay asks the user to
// turn the phone back to vertical. Desktop is never affected.
function isTouchDevice(){return ('ontouchstart' in window)||(navigator.maxTouchPoints&&navigator.maxTouchPoints>0)}
function rotUpdate(){
  var ov=$('rotOv');if(!ov)return;
  var landscape=window.innerWidth>window.innerHeight;
  if(isTouchDevice()&&landscape){ov.classList.add('on')}else{ov.classList.remove('on')}
}
function rotLock(){try{if(screen.orientation&&screen.orientation.lock){screen.orientation.lock('portrait').catch(function(){})}}catch(e){}}
rotUpdate();window.addEventListener('resize',rotUpdate);window.addEventListener('orientationchange',function(){setTimeout(rotUpdate,200);rotLock()});
})()
</script>
)HTML";
