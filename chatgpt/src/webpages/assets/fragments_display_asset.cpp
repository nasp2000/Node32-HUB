#include "fragments_display_asset.h"

const char PAGE_DISPLAY_SETTINGS[] PROGMEM = R"DISPLAY(
        <div style='border:2px solid #3b82f6;border-radius:8px;padding:20px;background:#0f172a;margin-top:16px'>
          <h2 style='margin-top:0;font-size:18px;color:#60a5fa;text-align:left' data-i18n='dispTitle'>&#128421;&#65039; Display</h2>
          <style>
            #sec-display .disp-grid{display:grid;grid-template-columns:1fr;gap:18px;align-items:start}
            @media(min-width:768px){#sec-display .disp-grid{grid-template-columns:1fr 1fr}}
            #sec-display .disp-row{display:flex;align-items:center;justify-content:space-between;gap:12px;margin:10px 0;text-align:left}
            #sec-display .disp-row label{font-size:14px;color:#dbeafe;margin:0}
            #sec-display .disp-row select{width:auto;min-width:120px}
            #sec-display .disp-row input[type=range]{width:60%;min-width:120px}
            #sec-display fieldset{border:1px solid #1e66c7;border-radius:6px;padding:8px 12px;margin:10px 0;text-align:left}
            #sec-display legend{font-size:13px;color:#93c5fd;padding:0 6px}
            #sec-display .disp-check{display:flex;align-items:center;gap:8px;font-size:13px;color:#dbeafe;margin:4px 0}
            #sec-display .disp-check input{width:auto}
            #sec-display .disp-panel{background:#020617;border:2px solid #3b82f6;border-radius:8px;padding:12px;max-width:360px;margin:0 auto;display:flex;flex-direction:column;justify-content:center;gap:6px;min-height:110px;transition:transform .2s ease,opacity .2s ease;box-sizing:border-box}
            #sec-display .disp-line{font-family:ui-monospace,SFMono-Regular,Menlo,Consolas,monospace;font-size:12px;line-height:1.4;color:#dbeafe;text-align:center;white-space:nowrap;overflow:hidden;text-overflow:ellipsis;min-height:1.4em}
            #sec-display .disp-line.disp-dim{color:#93c5fd}
            #sec-display .disp-meta{font-size:12px;color:#94a3b8;margin-top:10px;text-align:center}
            #sec-display .disp-save{display:flex;gap:8px;justify-content:center;margin-top:14px}
          </style>
          <div class='disp-grid'>
            <div class='disp-controls'>
              <div class='disp-row'>
                <label for='disp_brightness' data-i18n='dispBrightness'>&#9728;&#65039; Brightness</label>
                <input type='range' id='disp_brightness' min='10' max='100' step='5' value='100'>
                <span id='disp_brightness_val' style='font-size:13px;color:#93c5fd;min-width:42px;text-align:right'>100%</span>
              </div>
              <div class='disp-row' id='disp_rot_row'>
                <label for='disp_rotation' data-i18n='dispRotation'>&#128260; Rotation</label>
                <select id='disp_rotation'>
                  <option value='0'>0&deg;</option>
                  <option value='2'>180&deg;</option>
                </select>
              </div>
              <fieldset id='disp_lines_row'>
                <legend data-i18n='dispLines'>Lines</legend>
                <label class='disp-check'><input type='checkbox' id='disp_line1' checked><span data-i18n='dispLine1'>Network</span></label>
                <label class='disp-check'><input type='checkbox' id='disp_line2' checked><span data-i18n='dispLine2'>Uptime / heap / storage</span></label>
                <label class='disp-check'><input type='checkbox' id='disp_line3' checked><span data-i18n='dispLine3'>Status cards</span></label>
              </fieldset>
              <div class='disp-row' id='disp_content_row'>
                <label for='disp_content' data-i18n='dispContent'>&#128203; Content</label>
                <select id='disp_content'>
                  <option value='all' data-i18n='dispContentAll'>All cards</option>
                  <option value='primary' data-i18n='dispContentPrimary'>Primary card only</option>
                </select>
              </div>
              <div class='disp-save'>
                <button type='button' class='btn' id='disp_save' style='padding:10px 24px' data-i18n='btnSave'>&#128190; Save</button>
              </div>
              <div id='disp_msg' class='desc' style='margin-top:10px;text-align:center;font-size:12px' role='status' aria-live='polite'></div>
            </div>
            <div class='disp-preview'>
              <div id='disp_panel' class='disp-panel'>
                <div id='disp_l1' class='disp-line'>&#8212;</div>
                <div id='disp_l2' class='disp-line disp-dim'>&#8212;</div>
                <div id='disp_l3' class='disp-line'>&#8212;</div>
              </div>
              <div id='disp_meta' class='disp-meta' data-i18n='dispPreviewHint'>Preview of the status screen (drawn by this page).</div>
            </div>
          </div>
        </div>
)DISPLAY";
