#include "fragments_storage_asset.h"

const char PAGE_STORAGE_SETTINGS[] PROGMEM = R"STORAGE(
        <div style='border:2px solid #3b82f6;border-radius:8px;padding:20px;background:#0f172a;margin-top:16px'>
          <div id='sd_info' class='info-item mono'>Getting status...</div>
          <div style='margin-top:14px;display:grid;grid-template-columns:1fr 1fr 1fr;gap:8px;max-width:400px;margin-left:auto;margin-right:auto'>
                <button type='button' class='btn' id='sd_mount' style='background:#2563eb;color:white;padding:10px 16px;font-size:13px;border:1px solid #2563eb;white-space:nowrap' data-i18n='sdMountBtn' title='Mount SD card' data-i18n-title='sdTipMount'>&#128194; Mount</button>
                <button type='button' class='btn' id='sd_unmount' style='background:#1e40af;color:white;padding:10px 16px;font-size:13px;border:1px solid #1e40af;white-space:nowrap' data-i18n='sdUnmountBtn' title='Unmount SD card' data-i18n-title='sdTipUnmount'>&#128228; Unmount</button>
                <button type='button' class='btn' id='sd_refresh' style='background:#3b82f6;color:white;padding:10px 16px;font-size:13px;border:1px solid #3b82f6;white-space:nowrap' data-i18n='sdRefreshBtn' title='Refresh SD status' data-i18n-title='sdTipRefresh'>&#128260; Refresh</button>
          </div>
          <!-- Action feedback (mount/unmount/refresh). auto.js writes it via
               window._sdFeedback; it stays empty until an action happens. -->
          <div id='sd_msg' class='desc' style='margin-top:10px;text-align:center;font-size:12px' role='status' aria-live='polite'></div>
        </div>

        <div id='sd_usb_pen_row' style='display:none;border:2px solid #3b82f6;border-radius:8px;padding:16px 20px;background:#0f172a;margin-top:16px;text-align:left'>
          <label style='display:flex;align-items:center;gap:10px;cursor:pointer' title='USB pen support (off frees heap, on remounts /usb)' data-i18n-title='sdTipUsbPen'>
            <input type='checkbox' id='sd_usb_pen' style='width:16px;height:16px;accent-color:#3b82f6'>
            <span style='font-size:14px;color:#e2e8f0;font-weight:600' data-i18n='sdUsbPen'>Suporte USB-pen</span>
          </label>
          <div style='font-size:12px;color:#94a3b8;margin-top:8px' data-i18n='sdUsbPenHint'>USB pen files appear in the File Explorer as USB Pen storage. Turning support off frees heap and unmounts /usb.</div>
        </div>

        <div style='border:2px solid #3b82f6;border-radius:8px;padding:20px;background:#0f172a;margin-top:20px'>
          <h2 style='margin-top:0;font-size:18px;color:#60a5fa;text-align:left' data-i18n='sdSavingTitle'>&#9881;&#65039; Save received data (microSD / Flash / PSRAM):</h2>

          <div style='background:#1e3a8a;border:1px solid #3b82f6;padding:12px;margin:12px 0;font-size:13px;line-height:1.8;color:#e0e7ff;border-radius:6px;text-align:left'>
            <div data-i18n-html='sdInfoBuf'>&#9203; <strong style='color:#60a5fa'>Buffer write:</strong> writes in bulk after an idle period.</div>
            <div data-i18n-html='sdInfoActive'>&#10004;&#65039; <strong style='color:#60a5fa'>Active:</strong> <strong style='color:#10b981'>Yes</strong> saves data · <strong style='color:#ef4444'>No</strong> discards after use.</div>
            <div data-i18n-html='sdInfoFormat'>&#128196; <strong style='color:#60a5fa'>Format:</strong> .txt (timestamped) · .csv · .bin.</div>
            <div data-i18n-html='sdInfoEmail'>&#128231; <strong style='color:#60a5fa'>Email:</strong> sends each line by e-mail too.</div>
            <div style='margin-top:8px;padding-top:8px;border-top:1px solid #3b82f6;text-align:left' data-i18n-html='sdInfoModes'><strong style='color:#60a5fa'>&#128190; Where it is stored:</strong> <strong>microSD</strong> persistent · <strong>Flash</strong> auto-cleaned · <strong>PSRAM</strong> <strong style='color:#fbbf24'>volatile</strong> (lost on reboot).</div>
            <div style='margin-top:8px;padding-top:8px;border-top:1px solid #3b82f6;text-align:left' data-i18n-html='sdInfoFolder'><strong style='color:#10b981'>&#2139;&#65039; Folder:</strong> <strong>SystemName_MODULE_DD-MM-YYYY.ext</strong> in the system folder (<code>/data</code> on LittleFS).</div>
          </div>

          <div class='table-wrapper'>
          <table class='table' style='width:100%;margin-top:12px;border-collapse:collapse'>
           <thead>
            <tr style='background:#f0f0f0;border-bottom:2px solid #666'>
             <th style='padding:8px;text-align:center;font-weight:bold' data-i18n='sdThBuffer'>Buffer write:</th>
             <th style='padding:8px;text-align:center;font-weight:bold' data-i18n='sdThActive'>Active:</th>
             <th style='padding:8px;text-align:center;font-weight:bold' data-i18n='sdThFormat'>Format:</th>
             <th style='padding:8px;text-align:center;font-weight:bold' data-i18n='sdThEmail'>Email:</th>
            </tr>
           </thead>
           <tbody>
            <tr style='border-bottom:1px solid #ddd;background:#fafafa;height:20px'></tr>
            <tr style='border-bottom:1px solid #ddd'>
              <td style='padding:8px;text-align:center'><select id='sd_write_pause_ms' style='width:80px;padding:6px;border:1px solid #ccc;border-radius:4px;font-size:13px' title='Buffer write interval' data-i18n-title='sdTipWritePause'><option value='600000'>10m</option><option value='1800000' selected>30m</option><option value='3600000'>60m</option></select></td>
             <td style='padding:8px;text-align:center'><select id='sd_active' style='width:80px;padding:6px;border:1px solid #ccc;border-radius:4px;font-size:13px' title='Enable data saving' data-i18n-title='sdTipActive'><option value='1' selected>Yes</option><option value='0'>No</option></select></td>
             <td style='padding:8px;text-align:center'><select id='sd_format' style='width:80px;padding:6px;border:1px solid #ccc;border-radius:4px;font-size:13px' title='File output format' data-i18n-title='sdTipFormat'><option value='txt'>.txt</option><option value='csv' selected>.csv</option><option value='bin'>.bin</option></select></td>
             <td style='padding:8px;text-align:center'><select id='sd_email' style='width:80px;padding:6px;border:1px solid #ccc;border-radius:4px;font-size:13px' title='Send data by email' data-i18n-title='sdTipEmailReport'><option value='1' selected>Yes</option><option value='0'>No</option></select></td>
            </tr>
           </tbody>
          </table>
          </div>
        </div>

        <div style='border:2px solid #3b82f6;border-radius:8px;padding:20px;background:#0f172a;margin-top:20px'>
          <h2 style='margin-top:0;font-size:18px;color:#60a5fa;text-align:left' data-i18n='sdAutoCleanupTitle'>&#128465;&#65039; Auto Cleanup:</h2>
           <div class='table-wrapper'>
           <table class='table' style='width:100%;margin-top:12px;border-collapse:collapse'>
            <thead>
             <tr style='background:#f0f0f0;border-bottom:2px solid #666'>
               <th style='padding:8px;text-align:center;font-weight:bold' data-i18n='sdThCleanupThreshold'>Clean when &gt;:</th>
               <th style='padding:8px;text-align:center;font-weight:bold' data-i18n='sdThKeepDays'>Keep (days):</th>
             </tr>
            </thead>
            <tbody>
             <tr style='border-bottom:1px solid #ddd;background:#fafafa;height:20px'></tr>
             <tr style='border-bottom:1px solid #ddd'>
              <td style='padding:8px;text-align:center'><select id='sd_cleanup_threshold' style='width:80px;padding:6px;border:1px solid #ccc;border-radius:4px;font-size:13px' title='Cleanup trigger level' data-i18n-title='sdTipCleanupThreshold'><option value='50'>50%</option><option value='60'>60%</option><option value='70'>70%</option><option value='80' selected>80%</option><option value='85'>85%</option><option value='90'>90%</option><option value='95'>95%</option></select></td>
              <td style='padding:8px;text-align:center'><select id='sd_keep_days' style='width:80px;padding:6px;border:1px solid #ccc;border-radius:4px;font-size:13px' title='Days to keep data' data-i18n-title='sdTipKeepDays'><option value='0' selected>&#8734;</option><option value='30'>30</option><option value='90'>90</option><option value='180'>180</option><option value='360'>360</option></select></td>
             </tr>
            </tbody>
           </table>
           </div>
           <div style='margin-top:10px;padding:8px 12px;background:#1e3a8a;border:1px solid #60a5fa;border-radius:6px;font-size:12px;color:#cbd5e1;text-align:left' data-i18n-html='sdAutoCleanupNote'>
             &#128161; Deletes the oldest data folders above the limit. <strong>Keep (days)</strong>: keeps data newer than N days (&#8734; = no limit).
           </div>
        </div>

        <!--&#128190; Save Button -->
        <div class='actions' style='margin-top:16px;display:flex;gap:8px;justify-content:center'>
         <button type='button' class='btn' id='sd_save' style='background:#20a3b9;padding:10px 24px;font-size:14px;border:1px solid #20a3b9' data-i18n='btnSave' title='Save SD configuration' data-i18n-title='sdTipSave'>&#128190; Save</button>
        </div>
        <div id='sd_config_msg' class='desc' style='margin-top:12px;text-align:center'></div>
)STORAGE";
