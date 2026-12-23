#include "page_usb_server_asset.h"

const char PAGE_USB_SERVER[] PROGMEM = R"HTML(
<div class='page usb-server'>
  <div class='wrap'>
    <div class='actions nav-inicio'><a href='/' class='btn' data-i18n='btnHome' title='Go to home page' data-i18n-title='usbTipHome'>🏠 Home</a></div>
    <h1 data-i18n='usbServerPageTitle'>🧩 USB Server (USB/IP)</h1>
    <style>
      .usb-server .usb-card{background:#0f172a;border:2px solid #3b82f6;border-radius:8px;padding:20px;margin-top:16px;text-align:left}
      .usb-server .usb-card h2{text-align:left;margin-top:0;font-size:18px;color:#60a5fa}
      .usb-server .usb-card label{display:block;margin-bottom:4px;color:#60a5fa;font-weight:bold;text-align:left}
      .usb-server .usb-card .desc{text-align:left}
      .usb-server .usb-tip{background:#0f172a;border:2px solid #3b82f6;border-radius:8px;padding:12px 16px;margin-top:12px;text-align:left}
      .usb-server .usb-tip summary{cursor:pointer;color:#93c5fd;font-weight:bold;font-size:14px}
      .usb-server .usb-tip-body{margin-top:10px;color:#dbeafe;font-size:13px;line-height:1.55}
      .usb-server .usb-tip-step{margin:6px 0}
      .usb-server .usb-tip-cmd{background:#1e3a8a;border:1px solid #3b82f6;border-radius:6px;padding:10px 12px;color:#e0e7ff;font-size:12px;line-height:1.5;overflow-x:auto;margin:6px 0}
    </style>

    <details id='usb_server_howto' class='usb-tip'>
      <summary title='Example: share a USB device connected to this board with another computer on the network via USB/IP' data-i18n-title='usbTipHowTo' data-i18n='usbServerHowToSummary'>💡 How to use the shared USB from another PC (click to expand)</summary>
      <div class='usb-tip-body'>
        <div class='usb-tip-step' title='The device stays on the board; USB/IP exports it to the network. Only CDC-ACM devices are exported.' data-i18n-title='usbTipHowToStep1' data-i18n='usbServerHowToStep1'>1. Connect a USB-CDC (serial) device to the board USB Type-A port. It appears under USB Devices with its BusID (example: 1-1).</div>
        <div class='usb-tip-step' title='Linux needs the usbip tools and vhci-hcd; Windows uses usbip-win (usbip.exe). One PC per device at a time.' data-i18n-title='usbTipHowToStep2' data-i18n='usbServerHowToStep2'>2. On another PC on the same network, attach it using the board IP and the BusID shown above:</div>
        <pre class='usb-tip-cmd' title='Example commands with the board IP and BusID 1-1 — replace with the values shown on this page' data-i18n-title='usbTipHowToCmd'># Linux
sudo modprobe vhci-hcd
usbip list -r <span class='js-board-ip'>192.168.1.11</span>
usbip attach -r <span class='js-board-ip'>192.168.1.11</span> -b 1-1

# Windows (usbip-win)
usbip.exe list -r <span class='js-board-ip'>192.168.1.11</span>
usbip.exe attach -r <span class='js-board-ip'>192.168.1.11</span> -b 1-1</pre>
        <div class='usb-tip-step' title='The board RX buffer and alert rules still see incoming serial lines while the device is attached remotely.' data-i18n-title='usbTipHowToStep3' data-i18n='usbServerHowToStep3'>3. The device appears on that PC as a local port (e.g. /dev/ttyUSB0 or COMx) and traffic also reaches the board RX buffer and rules. Release it with usbip detach -p 0 or Disconnect clients.</div>
      </div>
    </details>

    <div class='usb-card'>
      <h2 data-i18n='usbServerStatusTitle' title='Live USB/IP server status' data-i18n-title='usbTipStatusTitle'>📊 Status</h2>
      <div id='usb_server_status' class='mono' title='Live server state, port, clients, RX/TX counters and USB pen status' data-i18n-title='usbTipStatusBox' style='background:#1e3a8a;padding:12px;border-radius:8px;border:1px solid #3b82f6;color:#e0e7ff;font-size:13px' data-i18n='usbServerLoading'>Getting status...</div>
      <div id='usb_server_disconnect_row' style='text-align:center;margin-top:10px;display:none'>
        <button type='button' id='usb_server_disconnect' class='btn' title='Disconnect connected USB/IP clients' data-i18n-title='usbTipDisconnect' data-i18n='usbServerDisconnect'>Disconnect clients</button>
      </div>
      <div style='text-align:center;margin-top:10px'>
        <button type='button' id='usb_server_eject_pen' class='btn' title='Flush/unmount the USB pen and release MSC' data-i18n-title='usbTipEjectPen' data-i18n='usbServerEjectPen'>⏏️ Safe eject pen</button>
        <button type='button' id='usb_server_restart_host' class='btn' title='Restart USB host and re-enumerate devices' data-i18n-title='usbTipRestartHost' data-i18n='usbServerRestartHost'>🔄 Restart USB host</button>
      </div>
    </div>

    <div class='usb-card'>
      <h2 data-i18n='usbServerDevicesTitle' title='USB-CDC devices connected to the board' data-i18n-title='usbTipDevicesTitle'>🔌 USB Devices</h2>
      <div id='usb_server_devices' class='mono' title='Connected USB devices with BusID; use Reset to re-enumerate a slot' data-i18n-title='usbTipDevicesBox' style='background:#1e3a8a;padding:12px;border-radius:8px;border:1px solid #3b82f6;color:#e0e7ff;font-size:13px;white-space:pre-wrap' data-i18n='usbServerDevicesLoading'>Getting devices...</div>
    </div>

    <div class='usb-card'>
      <h2 data-i18n='usbServerConfigTitle' title='USB/IP server settings' data-i18n-title='usbTipConfigTitle'>⚙️ Configuration</h2>

      <div style='background:#1e3a8a;border:1px solid #3b82f6;padding:12px;margin:0 0 16px 0;font-size:13px;line-height:1.8;color:#e0e7ff;border-radius:8px' title='Quick description of the USB/IP server settings' data-i18n-title='usbTipInfoDesc' data-i18n-html='usbServerInfoDesc'>
        <div>🖧 <strong style='color:#60a5fa'>USB/IP:</strong> Exports USB-CDC devices to network clients.</div>
        <div>📡 <strong style='color:#60a5fa'>Port:</strong> TCP port where the server listens (default 3240).</div>
        <div>⏱️ <strong style='color:#60a5fa'>RX Timeout:</strong> Socket receive timeout.</div>
        <div>🔄 <strong style='color:#60a5fa'>IN Timeout:</strong> Maximum wait for RX data on IN requests.</div>
      </div>

      <form id='usb_server_form'>
        <label style='display:flex;gap:8px;align-items:center;margin-bottom:12px;color:#60a5fa;font-weight:bold'>
          <input type='checkbox' id='usb_server_enabled' checked title='Enable USB server' data-i18n-title='usbTipEnable'>
          <span data-i18n='usbServerEnabledLbl'>Enable USB/IP server</span>
        </label>

        <label style='display:flex;gap:8px;align-items:center;margin-bottom:12px;color:#60a5fa;font-weight:bold'>
          <input type='checkbox' id='usb_server_read_only' title='Reject host-to-device bulk writes (read-only export)' data-i18n-title='usbTipReadOnly'>
          <span data-i18n='usbServerReadOnlyLbl'>Read-only export (block bulk OUT)</span>
        </label>

        <label style='display:block;margin-bottom:4px;color:#60a5fa;font-weight:bold' title='TCP port for USB/IP server' data-i18n-title='usbTipPort' data-i18n='usbServerPortLbl'>TCP Port:</label>
        <input type='number' id='usb_server_port' min='1' max='65535' value='3240' title='TCP port for USB/IP server' data-i18n-title='usbTipPort' style='width:100%;margin-bottom:12px'>

        <label style='display:block;margin-bottom:4px;color:#60a5fa;font-weight:bold' title='Socket receive timeout (ms)' data-i18n-title='usbTipRxTimeout' data-i18n='usbServerRecvTimeoutLbl'>Timeout RX (ms):</label>
        <input type='number' id='usb_server_recv_timeout' min='100' max='60000' value='1200' title='Socket receive timeout (ms)' data-i18n-title='usbTipRxTimeout' style='width:100%;margin-bottom:12px'>

        <label style='display:block;margin-bottom:4px;color:#60a5fa;font-weight:bold' title='Max wait for IN request data (ms)' data-i18n-title='usbTipInTimeout' data-i18n='usbServerInWaitLbl'>Timeout IN (ms):</label>
        <input type='number' id='usb_server_in_wait' min='20' max='5000' value='220' title='Max wait for IN request data (ms)' data-i18n-title='usbTipInTimeout' style='width:100%;margin-bottom:12px'>

        <label style='display:block;margin-bottom:4px;color:#60a5fa;font-weight:bold' title='Comma-separated IPv4 or CIDR allowlist; empty allows any client' data-i18n-title='usbTipAllow' data-i18n='usbServerAllowLbl'>Allowed client IPs:</label>
        <input type='text' id='usb_server_allowed' maxlength='160' value='' placeholder='192.168.1.0/24, 10.0.0.5' title='Comma-separated IPv4 or CIDR allowlist (empty = any client)' data-i18n-title='usbTipAllow' data-i18n-placeholder='usbServerAllowPh' style='width:100%;margin-bottom:12px'>

        <label style='display:block;margin-bottom:4px;color:#60a5fa;font-weight:bold' title='Comma-separated hex VID:PID pairs blocked from USB/IP export (empty = export all)' data-i18n-title='usbTipBlocked' data-i18n='usbServerBlockedLbl'>Blocked devices (VID:PID):</label>
        <input type='text' id='usb_server_blocked' maxlength='120' value='' placeholder='1a86:7523, 10c4:ea60' title='Comma-separated hex VID:PID pairs blocked from USB/IP export (empty = export all)' data-i18n-title='usbTipBlocked' data-i18n-placeholder='usbServerBlockedPh' style='width:100%;margin-bottom:12px'>

        <label style='display:block;margin-bottom:4px;color:#60a5fa;font-weight:bold' title='Comma-separated VID:PID=alias labels shown in the device list (cosmetic)' data-i18n-title='usbTipAliases' data-i18n='usbServerAliasesLbl'>Device aliases (VID:PID=Name):</label>
        <input type='text' id='usb_server_aliases' maxlength='255' value='' placeholder='1a86:7523=Programadora, 10c4:ea60=Sensor' title='Comma-separated VID:PID=alias labels for the device list (cosmetic)' data-i18n-title='usbTipAliases' data-i18n-placeholder='usbServerAliasesPh' style='width:100%;margin-bottom:12px'>

        <div id='usb_server_msg' class='desc' style='margin-top:12px;text-align:center;color:#10b981;font-weight:bold'></div>
      <div style='text-align:center;margin-top:16px'>
        <button type='button' class='btn' id='usb_server_save' title='Save USB server config' data-i18n-title='usbTipSave' data-i18n='btnSave'>💾 Save</button>
      </div>
      </form>
    </div>
  </div>

  <script>
  (function(){
    var statusEl = document.getElementById('usb_server_status');
    var enabledEl = document.getElementById('usb_server_enabled');
    var readOnlyEl = document.getElementById('usb_server_read_only');
    var portEl = document.getElementById('usb_server_port');
    var recvEl = document.getElementById('usb_server_recv_timeout');
    var inWaitEl = document.getElementById('usb_server_in_wait');
    var allowedEl = document.getElementById('usb_server_allowed');
    var blockedEl = document.getElementById('usb_server_blocked');
    var aliasesEl = document.getElementById('usb_server_aliases');
    var disconnectBtn = document.getElementById('usb_server_disconnect');
    var disconnectRow = document.getElementById('usb_server_disconnect_row');
    var ejectPenBtn = document.getElementById('usb_server_eject_pen');
    var restartHostBtn = document.getElementById('usb_server_restart_host');
    var msgEl = document.getElementById('usb_server_msg');
    var devicesEl = document.getElementById('usb_server_devices');

    var boardIp = (location.hostname && location.hostname !== 'localhost' && location.hostname !== '127.0.0.1') ? location.hostname : '192.168.1.11';
    var ipEls = document.querySelectorAll('#usb_server_howto .js-board-ip');
    for (var k = 0; k < ipEls.length; k++) ipEls[k].textContent = boardIp;

    function t(k, fb){
      try{
        if(typeof window._t === 'function') return window._t(k, fb);
      }catch(err){}
      return fb!==undefined ? fb : k;
    }

    function notify(text){
      window.customAlert(text);
    }

    function loadConfig(){
      return fetch('/api/usb-server-config', {cache:'no-store'})
        .then(function(r){ return r.json(); })
        .then(function(j){
          if(!j || j.success !== true) return;
          enabledEl.checked = !!j.enabled;
          if(readOnlyEl) readOnlyEl.checked = !!j.read_only;
          portEl.value = String(j.port || 3240);
          recvEl.value = String(j.recv_timeout_ms || 1200);
          inWaitEl.value = String(j.in_wait_timeout_ms || 220);
          allowedEl.value = j.allowed_clients || '';
          if(blockedEl) blockedEl.value = j.blocked_devices || '';
          if(aliasesEl) aliasesEl.value = j.device_aliases || '';
        })
        .catch(function(){
          msgEl.textContent = t('usbServerRequestFail','Request failed.');
        });
    }

    function loadStatus(){
      return fetch('/api/usb-server-status', {cache:'no-store'})
        .then(function(r){ return r.json(); })
        .then(function(j){
          if(!j || j.success !== true){
            statusEl.textContent = t('usbServerNoData','No USB Server data.');
            return;
          }
          var runningTxt = j.running ? t('usbServerRunning','Active') : t('usbServerStopped','Stopped');
          var activeTxt = String(j.active_clients || 0);
          if(j.active_import_ip){
            activeTxt += ' | ' + t('usbServerActiveImport','Import') + ': ' + j.active_import_ip +
              (j.active_import_busid ? ' (' + j.active_import_busid + ')' : '');
          }
          statusEl.textContent =
            t('usbServerStateLbl','State') + ': ' + runningTxt +
            ' | ' + t('usbServerPortLbl','TCP Port') + ': ' + String(j.port || 3240) +
            ' | ' + t('usbServerClientsLbl','Clients') + ': ' + activeTxt +
            (j.read_only ? ' | ' + t('usbServerReadOnlyBadge','READ-ONLY') : '') +
            ' | ' + t('usbServerPenLabel','USB pen: ') + (j.usb_pen_mounted ? t('usbServerPenMounted','mounted') : t('usbServerPenAbsent','not mounted')) +
            ' | ' + t('usbServerRxLbl','RX') + ': ' + String(j.rx_bytes || 0) + ' B' +
            ' | ' + t('usbServerTxLbl','TX') + ': ' + String(j.tx_bytes || 0) + ' B' +
            ' | ' + t('usbServerThroughput','Throughput') + ': ' + String(j.rx_bytes_per_sec || 0) + '/' + String(j.tx_bytes_per_sec || 0) + ' B/s';
          if(disconnectRow) disconnectRow.style.display = (j.active_clients || 0) > 0 ? 'block' : 'none';
          if(ejectPenBtn){ ejectPenBtn.disabled = !j.usb_pen_mounted; ejectPenBtn.style.opacity = j.usb_pen_mounted ? '1' : '0.45'; }
        })
        .catch(function(){
          statusEl.textContent = t('usbServerStatusError','Failed to get USB Server status.');
        });
    }

    function hex2(value){
      var n = parseInt(value || 0, 10);
      var s = n.toString(16).toUpperCase();
      return (s.length < 2 ? '0' + s : s);
    }

    function hex4(value){
      var n = parseInt(value || 0, 10);
      var s = n.toString(16).toUpperCase();
      while (s.length < 4) s = '0' + s;
      return s;
    }

    function speedText(value){
      var n = parseInt(value || 0, 10);
      if(n === 1) return t('usbSpeedLow','Low');
      if(n === 2) return t('usbSpeedFull','Full');
      if(n === 3) return t('usbSpeedHigh','High');
      if(n === 5) return t('usbSpeedSuper','Super');
      return t('usbSpeedUnknown','Unknown');
    }

    function loadDevices(){
      return fetch('/api/usb-server-devices', {cache:'no-store'})
        .then(function(r){ return r.json(); })
        .then(function(j){
          if(!j || j.success !== true || !j.devices){
            devicesEl.textContent = t('usbServerDevicesError','Failed to get USB devices.');
            return;
          }
          if(!j.devices.length){
            devicesEl.textContent = t('usbServerDevicesNone','No USB-CDC devices connected.');
            return;
          }

          devicesEl.textContent = '';
          var i;
          for(i = 0; i < j.devices.length; i++){
            var d = j.devices[i] || {};
            var desc = d.description ? ' | ' + d.description : '';
            var line =
              t('usbServerDevSlot','Slot') + ' ' + String(d.slot || 0) +
              ' | ' + t('usbServerDevAddr','Addr') + ' ' + String(d.dev_addr || 0) +
              ' | ' + t('usbServerDevSpeed','Speed') + ' ' + speedText(d.speed) +
              ' | VID:PID ' + hex4(d.vid) + ':' + hex4(d.pid) +
              ' | ' + t('usbServerDevBcd','BCD') + ' 0x' + hex4(d.bcd_device) +
              ' | IF ' + String(d.iface_class || 0) + '/' + String(d.iface_subclass || 0) + '/' + String(d.iface_protocol || 0) +
              ' | IN 0x' + hex2(d.in_ep_addr) + ' OUT 0x' + hex2(d.out_ep_addr) +
              ' | BusID ' + String(d.busid || ('1-' + String(d.dev_addr || 1))) +
            (d.alias ? ' | ' + t('usbServerDevAliasLbl','Alias') + ' ' + d.alias : '') +
            (d.exported === false ? ' | ' + t('usbServerDevBlocked','BLOCKED (not exported)') : '') +
            ' | RX ' + String(d.rx_bytes || 0) + ' B TX ' + String(d.tx_bytes || 0) + ' B' + desc;
            var row = document.createElement('div');
            row.style.cssText = 'display:flex;gap:8px;align-items:center;justify-content:space-between;flex-wrap:wrap;padding:2px 0';
            var txt = document.createElement('span');
            txt.textContent = line;
            row.appendChild(txt);
            if(d.exported !== false){
              var rb = document.createElement('button');
              rb.type = 'button';
              rb.className = 'btn';
              rb.textContent = t('usbServerResetSlot','Reset');
              rb.title = t('usbTipResetSlot','Close and re-open this USB slot to re-enumerate the device');
              rb.style.cssText = 'padding:3px 8px;font-size:11px;min-height:0;margin:0';
              rb.onclick = (function(slot, button){
                return function(){
                  disableBtn(button); button.disabled = true; showLoading();
                  fetch('/api/usb-server-reset-slot', {method:'POST', headers:{'Content-Type':'application/x-www-form-urlencoded'}, body:'slot='+encodeURIComponent(String(slot))})
                    .then(function(r){ return r.json(); })
                    .then(function(x){
                      if(x && x.success){ notify(t('usbServerResetScheduled','USB slot reset scheduled — device will re-enumerate.')); setTimeout(function(){ loadStatus(); loadDevices(); }, 1800); }
                      else notify(t('usbServerResetFail','Could not reset USB slot.') + (x && x.error ? ' (' + x.error + ')' : ''));
                    })
                    .catch(function(e){ notify(t('emailErrorPrefix','Error: ') + (e && e.message ? e.message : e)); })
                    .finally(function(){ hideLoading(); enableBtn(button); button.disabled = false; });
                };
              })(d.slot || 0, rb);
              row.appendChild(rb);
            }
            devicesEl.appendChild(row);
          }
        })
        .catch(function(){
          devicesEl.textContent = t('usbServerDevicesError','Failed to get USB devices.');
        });
    }

    document.getElementById('usb_server_save').addEventListener('click', function(){
      var btn=this;disableBtn(btn);showLoading();
      var fd = new FormData();
      fd.append('_html', '1');
      fd.append('enabled', enabledEl.checked ? '1' : '0');
      fd.append('read_only', (readOnlyEl && readOnlyEl.checked) ? '1' : '0');
      fd.append('port', String(parseInt(portEl.value || '3240', 10)));
      fd.append('recv_timeout_ms', String(parseInt(recvEl.value || '1200', 10)));
      fd.append('in_wait_timeout_ms', String(parseInt(inWaitEl.value || '220', 10)));
      fd.append('allowed_clients', allowedEl ? String(allowedEl.value || '') : '');
      fd.append('blocked_devices', blockedEl ? String(blockedEl.value || '') : '');
      fd.append('device_aliases', aliasesEl ? String(aliasesEl.value || '') : '');

      fetch('/api/usb-server-config', {method:'POST', body:fd})
        .then(function(r){ return r.json(); })
        .then(function(j){
          if(j && j.success){
            msgEl.textContent = t('usbServerSaveOk','Configuration saved.');
            notify(t('alertSaved','✅ Configuration saved!'));
            if(typeof showSavedCard==='function') showSavedCard();
            loadStatus();
            loadDevices();
            return;
          }
          var errMsg = t('usbServerSaveErr','Error saving configuration.');
          if(j && j.message){
            if(j.message === 'porta_invalida') errMsg = t('usbServerSaveErrPort','Invalid TCP port (1-65535).');
            else if(j.message === 'recv_timeout_invalido') errMsg = t('usbServerSaveErrRecv','Invalid RX timeout (100-60000 ms).');
            else if(j.message === 'in_wait_timeout_invalido') errMsg = t('usbServerSaveErrInWait','Invalid IN timeout (20-5000 ms).');
            else if(j.message === 'allowed_clients_invalido') errMsg = t('usbServerSaveErrAllow','Invalid client IP allowlist (IPv4 or CIDR, comma-separated).');
            else if(j.message === 'blocked_devices_invalido') errMsg = t('usbServerSaveErrBlocked','Invalid device blocklist (hex VID:PID pairs, comma-separated).');
            else if(j.message === 'device_aliases_invalido') errMsg = t('usbServerSaveErrAliases','Invalid device aliases (VID:PID=Name pairs, comma-separated).');
            else if(j.message === 'erro_guardar_littlefs') errMsg = t('usbServerSaveErrLittleFS','Storage error while saving.');
          }
          msgEl.textContent = errMsg;
          notify(t('alertSaveError','❌ Error saving'));
        })
        .catch(function(e){
          msgEl.textContent = t('usbServerRequestFail','Request failed.');
          notify(t('emailErrorPrefix','Error: ') + (e && e.message ? e.message : e));
        })
        .finally(function(){hideLoading();enableBtn(btn);});
    });

    if(disconnectBtn) disconnectBtn.addEventListener('click', function(){
      var btn = this;
      disableBtn(btn); showLoading();
      fetch('/api/usb-server-disconnect', {method:'POST', headers:{'Content-Type':'application/x-www-form-urlencoded'}, body:''})
        .then(function(r){ return r.json(); })
        .then(function(j){
          if(j && j.success){
            notify(t('usbServerDisconnected','Disconnected clients: ') + String(j.disconnected || 0));
            loadStatus();
            loadDevices();
          } else {
            notify(t('usbServerRequestFail','Request failed.'));
          }
        })
        .catch(function(e){ notify(t('emailErrorPrefix','Error: ') + (e && e.message ? e.message : e)); })
        .finally(function(){ hideLoading(); enableBtn(btn); });
    });

    if(ejectPenBtn) ejectPenBtn.addEventListener('click', function(){
      var btn = this;
      disableBtn(btn); showLoading();
      fetch('/api/usb-pen-eject', {method:'POST', headers:{'Content-Type':'application/x-www-form-urlencoded'}, body:''})
        .then(function(r){ return r.json(); })
        .then(function(j){
          if(j && j.success){ notify(t('usbServerEjectOk','USB pen safely ejected — unplug it now.')); loadStatus(); }
          else notify(t('usbServerEjectFail','Could not eject USB pen.') + (j && j.error ? ' (' + j.error + ')' : ''));
        })
        .catch(function(e){ notify(t('emailErrorPrefix','Error: ') + (e && e.message ? e.message : e)); })
        .finally(function(){ hideLoading(); enableBtn(btn); });
    });
    if(restartHostBtn) restartHostBtn.addEventListener('click', function(){
      var btn = this;
      disableBtn(btn); showLoading();
      fetch('/api/usb-server-restart-host', {method:'POST', headers:{'Content-Type':'application/x-www-form-urlencoded'}, body:''})
        .then(function(r){ return r.json(); })
        .then(function(j){
          if(j && j.success){ notify(t('usbServerRestartScheduled','USB host restart scheduled; devices will re-enumerate.')); setTimeout(function(){ loadStatus(); loadDevices(); }, 2500); }
          else notify(t('usbServerRequestFail','Request failed.'));
        })
        .catch(function(e){ notify(t('emailErrorPrefix','Error: ') + (e && e.message ? e.message : e)); })
        .finally(function(){ hideLoading(); enableBtn(btn); });
    });

    loadConfig().then(function(){
      loadStatus();
      loadDevices();
    }).catch(function(){
      statusEl.textContent = t('usbServerStatusError','Failed to get USB Server status.');
      devicesEl.textContent = t('usbServerDevicesError','Failed to get USB devices.');
    });
    setInterval(function(){
      if(document.hidden) return;
      loadStatus();
      loadDevices();
    }, 6000);
  })();
  </script>
</div>
)HTML";
