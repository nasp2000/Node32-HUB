import re, json, pathlib
src = pathlib.Path('chatgpt/src/web_monitor_pages.cpp').read_text()
a = src.index('void streamDataReceptionPage')
b = src.index('void streamSharedSerialMonitorPage')
blocks = re.findall(r'R"HTML\(([\s\S]*?)\)HTML"', src[a:b])
html = '\n'.join(blocks)
html = html.replace("</select><input type='text' id='cmd'",
    "<option value='rs232'>RS232</option><option value='modbus'>Modbus</option></select><input type='text' id='cmd'")
SAMPLE = "\n".join(("[TX> DVC? / MODE 1]" if i % 5 == 4 else "[RX] 12:0%d:0%d >DVC? / MODE 1< %s" % (i, i % 10, s)) for i, s in enumerate(
    ["OK 24.0V 4.2A", "OK 24.0V 4.3A", "OK 23.9V 4.1A", "OK 24.1V 4.4A",
     "OK 24.0V 4.2A", "OK 24.0V 4.3A", "OK 23.8V 4.0A", "OK 24.0V 4.2A", "OK 24.1V 4.5A", "OK 24.0V 4.2A"]))
STUB = """
<script>
window._lang={};window._t=function(k,d){return d!==undefined?d:k;};
window.customAlert=function(m){console.log('alert:',m);};
window.customConfirm=function(m,cb){cb(true);};
window._readApiReply=function(r){return r.json().then(function(j){return{j:j};}).catch(function(){return r.text().then(function(t){return{j:null,text:t,status:r.status};});});};
window._apiReplyText=function(rep){return (rep&&rep.text)?(('HTTP '+rep.status)+' — '+String(rep.text).replace(/<[^>]*>/g,' ').trim().slice(0,60)):'Error';};
window.__seq=0;
window.fetch=function(u,opt){
  u=String(u);
  if(u.indexOf('/api/received-text')===0){
    return Promise.resolve({ok:true,status:200,text:function(){return Promise.resolve(window.__TEXT__);}});
  }
  if(u.indexOf('/api/monitor-status')===0){
    return Promise.resolve({ok:true,status:200,json:function(){return Promise.resolve({buffer_seq:(++window.__seq),monitor_open:true});}});
  }
  if(u.indexOf('/api/clear-buffer')===0){window.__TEXT__='';return Promise.resolve({ok:true,status:200});}
  return Promise.resolve({ok:true,status:200,text:function(){return Promise.resolve('');},json:function(){return Promise.resolve({success:true,response:'OK'});}});
};
</script>
"""
html = html.replace("<script>window._localPagesNeverExpire=true;</script><script src='/auto.js'></script>",
                    "<script>window._localPagesNeverExpire=true;</script>" + STUB)
html = html.replace("</body></html>",
    "<script>try{localStorage.setItem('ui_lang_code','en');}catch(e){};window.__TEXT__=" + json.dumps(SAMPLE) + ";</script></body></html>")
out = pathlib.Path('tests/web/shots/data_reception.html')
out.write_text(html)
print('fixture written:', out, len(html), 'bytes')
