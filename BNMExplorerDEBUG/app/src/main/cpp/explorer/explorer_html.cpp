/*
█▀▀▄ █▄  █ █▄ ▄█ █▀▀▀ ▄  ▄ ▄▄▄  █  ▄▄  ▄ ▄▄  ▄▄  ▄ ▄▄
█▀▀▄ █ ▀▄█ █ ▀ █ █▀▀   ██  █  █ █ █  █ █▀   █▀▀▀ █▀
▀▀▀  ▀   ▀ ▀   ▀ ▀▀▀▀ ▀  ▀ █▀▀  ▀  ▀▀  ▀     ▀▀▀ ▀
                           ▀

                 ./explorer_html.cpp
            Serve the port 4192 interface
*/

#include "explorer_html.hpp"

namespace {

    const char k_html_a[] = R"HTML(<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width,initial-scale=1.0">
<title>BNM Explorer</title>
<style>
:root{
 --bg:#1c1c1c;--bg2:#292929;--bg3:#363636;--bg4:#545454;--card:var(--bg2);
 --sel:#393939;--sel-hover:#313131;--sel2:#959595;
 --fg:#f0f0f0;--fg-dim:#c6c6c6;--fg-mut:#a8a8a8;
 --kw:#cbcbcb;--type:#b2b2b2;--mth:#b2b2b2;--str:#c9c9c9;--num:#bdbdbd;
 --brd:#484848;--brd-light:#353535;
 --red:#464646;--red2:#606060;--grn:#3f3f3f;--grn2:#545454;
 --org:#454545;--org2:#5b5b5b;--blu:#464646;--blu2:#5e5e5e;--purp:#616161;
 --prop:#b2b2b2;--field:#cccccc;--method:#b2b2b2;
 --rad-sm:2px;--rad-md:2px;--rad-lg:2px;--rad-xl:2px;
 --mono:ui-monospace,SFMono-Regular,Consolas,'Liberation Mono',monospace;
 --hit:30px;--row:28px;--asm:clamp(236px,22vw,350px);
 color-scheme:dark;
}
*{box-sizing:border-box;margin:0;padding:0;font-family:Arial,"Liberation Sans",Helvetica,sans-serif;-webkit-tap-highlight-color:transparent;}
body{background:var(--bg);color:var(--fg);display:flex;flex-direction:column;height:100vh;overflow:hidden;font-size:12px;line-height:1.35;}
.i{width:13px;height:13px;stroke:currentColor;fill:none;stroke-width:2;stroke-linecap:round;stroke-linejoin:round;flex-shrink:0;vertical-align:middle;}
.toolbar{background:var(--bg2);padding:4px 8px;border-bottom:1px solid var(--brd);display:flex;gap:8px;align-items:center;z-index:20;}
.brand{display:flex;align-items:center;gap:6px;font-weight:600;font-size:12px;letter-spacing:.4px;color:var(--fg);text-transform:uppercase;}
.badge{background:var(--bg);border:1px solid var(--brd);padding:1px 5px;border-radius:var(--rad-sm);font-size:12px;color:var(--fg-dim);font-family:var(--mono);}
.workspace{display:flex;flex:1;overflow:hidden;padding:0;gap:0;position:relative;}
.sidebar-overlay{display:none;position:fixed;top:0;left:0;right:0;bottom:0;background:rgba(0,0,0,.6);z-index:40;}
.sidebar{width:300px;background:var(--bg2);border-right:1px solid var(--brd);display:flex;flex-direction:column;overflow:hidden;flex-shrink:0;}
.side-hdr{background:var(--bg2);padding:0;border-bottom:1px solid var(--brd);display:flex;align-items:stretch;}
.side-tab{flex:1;text-align:center;padding:6px 4px;cursor:pointer;color:var(--fg-dim);font-weight:500;border-bottom:2px solid transparent;user-select:none;display:flex;gap:5px;align-items:center;justify-content:center;}
.side-tab:hover{color:var(--fg);background:var(--bg3);}
.side-tab.active{color:var(--fg);border-bottom-color:var(--sel2);background:var(--bg);}
.side-pane{display:none;flex:1;min-height:0;flex-direction:column;}
.side-pane.active{display:flex;}
.side-tools{padding:6px;display:flex;flex-direction:column;gap:5px;border-bottom:1px solid var(--brd);background:var(--bg2);}
.side-tools .hint{color:var(--fg-mut);font-size:12px;line-height:1.4;}
.tree-wrap{flex:1;overflow-y:auto;padding:2px 0;background:var(--bg);}
::-webkit-scrollbar{width:8px;height:8px;}
::-webkit-scrollbar-thumb{background:var(--bg4);border-radius:0;}
::-webkit-scrollbar-thumb:hover{background:var(--fg-mut);}
::-webkit-scrollbar-track{background:var(--bg);}
::-webkit-scrollbar-corner{background:var(--bg);}
.tree-node{list-style:none;padding-left:12px;}
.tree-nc{display:flex;align-items:center;padding:2px 6px;cursor:pointer;white-space:nowrap;user-select:none;border-radius:0;height:20px;}
.tree-nc{background:transparent;color:inherit;}
.tree-nc:hover{background:var(--bg3);}
.tree-nc.active{background:var(--sel);color:#fff;}
.tree-nc .nm{overflow:hidden;text-overflow:ellipsis;}
.arr{display:inline-flex;align-items:center;justify-content:center;width:12px;height:12px;margin-right:2px;color:var(--fg-mut);}
.arr .i{width:11px;height:11px;}
.arr.open{transform:rotate(90deg);}
.ico{width:13px;height:13px;margin-right:5px;display:inline-flex;align-items:center;justify-content:center;flex-shrink:0;color:var(--fg-dim);}
.ico .i{width:13px;height:13px;}
.ico.t-class{color:var(--type);}
.ico.t-struct{color:var(--str);}
.ico.t-enum{color:var(--mth);}
.ico.t-iface{color:var(--fg-dim);}
.kids{display:none;}
.kids.open{display:block;}
.cnt{color:var(--fg-mut);margin-left:6px;font-size:12px;font-family:var(--mono);}
.main-area{flex:1;display:flex;flex-direction:column;overflow:hidden;background:var(--bg);min-width:0;}
.tabs{display:flex;background:var(--bg2);border-bottom:1px solid var(--brd);overflow-x:auto;padding:0;gap:0;}
.tab{padding:6px 10px;background:transparent;border:none;border-bottom:2px solid transparent;cursor:pointer;white-space:nowrap;flex-shrink:0;color:var(--fg-dim);font-weight:500;font-size:12px;display:flex;align-items:center;gap:5px;user-select:none;}
.tab:hover{background:var(--bg3);color:var(--fg);}
.tab.active{background:var(--bg);color:var(--fg);border-bottom-color:var(--sel2);}
.panel{flex:1;overflow:auto;background:var(--bg);display:none;}
.panel.active{display:flex;flex-direction:column;}
.scene-mgr{display:flex;flex:1;overflow:hidden;min-height:0;}
.hier{width:310px;border-right:1px solid var(--brd);display:flex;flex-direction:column;background:var(--bg);flex-shrink:0;min-height:0;}
.hier-hdr{background:var(--bg2);padding:6px;border-bottom:1px solid var(--brd);display:flex;flex-direction:column;gap:5px;}
.hier-title-row{display:flex;justify-content:space-between;align-items:center;gap:6px;}
.hier-title{font-weight:600;color:var(--fg);text-transform:uppercase;font-size:12px;letter-spacing:.5px;}
.insp{flex:1;overflow-y:auto;background:var(--bg);min-width:0;}
.insp-hdr{padding:6px 8px;border-bottom:1px solid var(--brd);display:flex;align-items:center;gap:6px;background:var(--bg2);position:sticky;top:0;z-index:10;}
.insp-hdr .inp{flex:1;font-size:12px;font-weight:600;background:transparent;border:1px solid transparent;}
.insp-hdr .inp:focus{border-color:var(--sel2);background:var(--bg);}
.comp{margin:0;border:none;border-bottom:1px solid var(--brd);background:var(--bg);}
.comp-hdr{background:var(--bg2);padding:4px 8px;display:flex;align-items:center;cursor:pointer;user-select:none;gap:6px;font-weight:600;}
.comp-hdr:hover{background:var(--bg3);}
.comp-body{display:none;padding:0;}
.comp-body.open{display:block;}
.row{display:flex;align-items:center;border-bottom:1px solid var(--brd-light);min-height:24px;}
.row:last-child{border-bottom:none;}
.row:hover{background:var(--bg2);}
.lbl{width:38%;overflow:hidden;text-overflow:ellipsis;white-space:nowrap;padding:3px 8px;color:var(--prop);border-right:1px solid var(--brd-light);flex-shrink:0;font-size:12px;font-family:var(--mono);}
.val{flex:1;display:flex;gap:4px;padding:3px 8px;align-items:center;flex-wrap:wrap;min-width:0;}
.vl{color:var(--fg-mut);margin-right:2px;font-size:12px;}
.code-view{font-family:var(--mono);font-size:12px;line-height:1.55;padding:8px 12px;white-space:pre;background:var(--bg);}
.c-kw{color:var(--kw);font-family:inherit;}
.c-ty{color:var(--type);font-family:inherit;}
.c-mt{color:var(--mth);font-family:inherit;}
.c-st{color:var(--str);font-family:inherit;}
.c-cm{color:var(--fg-mut);font-family:inherit;}
.c-nm{color:var(--num);font-family:inherit;}
.c-fn{color:var(--mth);font-family:inherit;}
.c-gl{color:var(--str);font-family:inherit;}
.c-op{color:var(--fg-dim);font-family:inherit;}
.table{width:100%;border-collapse:collapse;border:1px solid var(--brd);}
.table th,.table td{padding:3px 8px;border:1px solid var(--brd);text-align:left;}
.table th{background:var(--bg2);font-weight:600;color:var(--fg);}
.btn{background:var(--bg3);color:var(--fg);border:1px solid var(--brd);padding:0 8px;height:22px;border-radius:var(--rad-sm);cursor:pointer;display:inline-flex;align-items:center;justify-content:center;gap:5px;outline:none;flex-shrink:0;font-size:12px;font-weight:500;white-space:nowrap;}
.btn:hover{background:var(--bg4);border-color:var(--fg-mut);}
.btn:active{background:var(--bg2);}
.btn-red{background:var(--red);border-color:var(--red2);color:#d4d4d4;}
.btn-red:hover{background:var(--red2);}
.btn-grn{background:var(--grn);border-color:var(--grn2);color:#e8e8e8;}
.btn-grn:hover{background:var(--grn2);}
.btn-org{background:var(--bg3);border-color:var(--org2);color:var(--mth);}
.btn-org:hover{background:var(--red);color:#d4d4d4;}
.btn-blu{background:var(--blu);border-color:var(--blu2);color:#e7e7e7;}
.btn-blu:hover{background:var(--blu2);}
.btn-live{background:var(--bg3);}
.btn-live.active{background:var(--grn);border-color:var(--grn2);}
.btn-ic{padding:0;width:22px;}
.btn-sm{height:18px;padding:0 6px;font-size:12px;}
.inp{background:var(--bg);border:1px solid var(--brd);color:var(--fg);padding:0 6px;height:22px;border-radius:var(--rad-sm);width:100%;outline:none;font-size:12px;}
.inp:focus{border-color:var(--sel2);}
.inp:disabled{opacity:.45;cursor:not-allowed;}
.inp::placeholder{color:var(--fg-mut);}
select.inp{padding:0 4px;}
.srch{background:var(--bg);border:1px solid var(--brd);color:var(--fg);padding:0 8px;height:22px;border-radius:var(--rad-sm);width:260px;outline:none;font-size:12px;}
.srch:focus{border-color:var(--sel2);}
.ctrl-res{font-family:var(--mono);background:var(--bg);padding:2px 6px;border:1px solid var(--brd);border-radius:var(--rad-sm);flex:1;margin-left:4px;min-height:22px;display:flex;align-items:center;font-size:12px;}
.seg{display:inline-flex;border:1px solid var(--brd);border-radius:var(--rad-sm);overflow:hidden;flex-shrink:0;}
.seg button{background:var(--bg);color:var(--fg-dim);border:none;border-right:1px solid var(--brd);padding:0 8px;height:20px;cursor:pointer;font-size:12px;font-weight:500;}
.seg button:last-child{border-right:none;}
.seg button:hover{color:var(--fg);background:var(--bg3);}
.seg button.on{background:var(--sel);color:#fff;}
.chip{display:inline-flex;align-items:center;gap:4px;height:18px;padding:0 6px;border:1px solid var(--brd);border-radius:var(--rad-sm);background:var(--bg);color:var(--fg-dim);cursor:pointer;font-size:12px;user-select:none;}
.chip:hover{color:var(--fg);}
.chip .sq{width:8px;height:8px;border:1px solid var(--fg-mut);background:transparent;}
.chip.on{color:var(--fg);}
.chip.on .sq{background:currentColor;border-color:currentColor;}
.chip.k-class.on{color:var(--type);}
.chip.k-method.on{color:var(--method);}
.chip.k-field.on{color:var(--field);}
.chip.k-property.on{color:var(--prop);}
.chips{display:flex;gap:4px;flex-wrap:wrap;}
.loop-row{display:flex;align-items:center;gap:6px;padding:3px 8px;border-bottom:1px solid var(--brd-light);}
.loop-row:hover{background:var(--bg2);}
.loop-id{font-family:var(--mono);font-size:12px;flex:1;overflow:hidden;text-overflow:ellipsis;white-space:nowrap;color:var(--type);}
.script-hdr{background:var(--bg2);}
.builtin-hdr{background:var(--bg2);}
.modal-overlay{position:fixed;top:0;left:0;right:0;bottom:0;background:rgba(0,0,0,.7);display:none;z-index:100;align-items:center;justify-content:center;padding:12px;}
.modal-overlay.open{display:flex;}
.modal-box{background:var(--bg2);border:1px solid var(--brd);border-radius:var(--rad-xl);width:460px;max-width:96vw;max-height:82vh;display:flex;flex-direction:column;overflow:hidden;box-shadow:0 8px 24px rgba(0,0,0,.6);}
.modal-hdr{padding:6px 10px;background:var(--bg3);border-bottom:1px solid var(--brd);display:flex;justify-content:space-between;align-items:center;font-weight:600;}
.modal-body{flex:1;overflow-y:auto;padding:4px;background:var(--bg);}
.add-comp-cat-hdr{padding:4px 8px;background:var(--bg2);border-bottom:1px solid var(--brd);cursor:pointer;font-weight:600;margin-bottom:1px;}
.add-comp-cat-hdr:hover{background:var(--bg3);}
.add-comp-items{display:none;margin-bottom:2px;}
.add-comp-items.open{display:block;}
.add-comp-item{padding:3px 14px;cursor:pointer;border-bottom:1px solid var(--brd-light);}
.add-comp-item:hover{background:var(--sel);color:#fff;}
.coll-row{padding:4px 8px;border-bottom:1px solid var(--brd-light);display:flex;align-items:center;gap:8px;}
.coll-row.clk{cursor:pointer;}
.coll-row.clk:hover{background:var(--sel);}
.coll-idx{min-width:34px;color:var(--fg-mut);font-family:var(--mono);font-size:12px;word-break:break-all;}
.coll-val{flex:1;overflow:hidden;text-overflow:ellipsis;white-space:nowrap;color:var(--fg);}
.coll-ty{color:var(--type);font-size:12px;white-space:nowrap;}
.inst-item{padding:4px 8px;cursor:pointer;border-bottom:1px solid var(--brd-light);display:flex;align-items:center;justify-content:space-between;gap:8px;}
.inst-item:hover{background:var(--sel);color:#fff;}
.btn-freeze{background:var(--bg3);border-color:var(--red2);color:var(--mth);}
.btn-freeze.active{background:var(--red);border-color:var(--red2);color:#d4d4d4;}
.btn-dump{background:var(--blu);border-color:var(--blu2);color:#e7e7e7;}
.btn-dump:hover{background:var(--blu2);}
.dump-advanced-toggle{display:flex;align-items:center;gap:5px;color:var(--fg-dim);font-size:12px;white-space:nowrap;cursor:pointer;user-select:none;}
.dump-advanced-toggle input{margin:0;accent-color:var(--org);}
.hier-btns{display:flex;gap:3px;flex-wrap:wrap;}
.dump-pre{margin:0;white-space:pre;font-family:var(--mono);font-size:12px;color:var(--fg);overflow:auto;flex:1;padding:6px;background:var(--bg);}
.calls-row{display:flex;gap:6px;align-items:baseline;padding:2px 8px;border-bottom:1px solid var(--brd-light);font-family:var(--mono);font-size:12px;white-space:nowrap;}
.calls-row:hover{background:var(--bg2);}
.calls-row .cr-t{color:var(--fg-mut);min-width:58px;}
.calls-row .cr-c{color:var(--type);}
.calls-row .cr-f{color:var(--mth);font-weight:600;}
.calls-row .cr-a{color:var(--str);white-space:normal;word-break:break-all;}
.calls-row .cr-cb{color:var(--fg-dim);cursor:pointer;margin-left:auto;padding-left:12px;}
.calls-row .cr-cb:hover{color:var(--fg);text-decoration:underline;}
.calls-m{display:flex;align-items:center;gap:6px;padding:3px 8px;border-bottom:1px solid var(--brd-light);font-size:12px;}
.calls-m.ign{opacity:.45;}
.callers{padding:4px 8px;background:var(--bg2);border-bottom:1px solid var(--brd);font-family:var(--mono);font-size:12px;display:flex;gap:10px;flex-wrap:wrap;}
.callers span{cursor:pointer;color:var(--fg-dim);}
.callers span:hover{color:var(--fg);}
.callers b{color:var(--mth);font-weight:600;margin-left:3px;}
.pulse-dot{width:7px;height:7px;border-radius:50%;background:var(--sel2);display:inline-block;margin-right:3px;}
.pulse-dot.off{background:var(--fg-mut);}
.mono-tag{font-size:12px;background:var(--bg);border:1px solid var(--brd);color:var(--fg-dim);padding:0 4px;border-radius:var(--rad-sm);margin-left:4px;font-family:var(--mono);}
.mobile-only{display:none;}
.vlist{flex:1;overflow:auto;position:relative;background:var(--bg);}
.vlist-sp{position:relative;width:100%;}
.vrow{position:absolute;left:0;right:0;height:20px;display:flex;align-items:center;white-space:nowrap;cursor:pointer;user-select:none;padding-right:6px;}
.vrow:hover{background:var(--bg3);}
.vrow.active{background:var(--sel);color:#fff;}
.vrow.off{opacity:.45;}
.vrow .nm{overflow:hidden;text-overflow:ellipsis;}
.vrow .guide{position:absolute;top:0;bottom:0;width:1px;background:var(--brd-light);}
.vrow .cn{color:var(--fg-mut);font-size:12px;margin-left:5px;font-family:var(--mono);}
.sr-row{display:flex;align-items:center;gap:6px;padding:0 8px;height:20px;cursor:pointer;white-space:nowrap;overflow:hidden;}
.sr-row:hover{background:var(--bg3);}
.sr-k{width:11px;height:11px;flex-shrink:0;display:inline-block;border:1px solid currentColor;}
.sr-k.class{color:var(--type);background:var(--type);}
.sr-k.method{color:var(--method);}
.sr-k.field{color:var(--field);border-radius:50%;}
.sr-k.property{color:var(--prop);transform:rotate(45deg) scale(.8);}
.sr-n{color:var(--fg);overflow:hidden;text-overflow:ellipsis;}
.sr-t{color:var(--fg-mut);overflow:hidden;text-overflow:ellipsis;font-family:var(--mono);font-size:12px;}
.sr-c{color:var(--fg-dim);margin-left:auto;padding-left:8px;font-size:12px;overflow:hidden;text-overflow:ellipsis;}
.mem-bar{display:flex;gap:6px;align-items:center;flex-wrap:wrap;padding:4px 8px;background:var(--bg2);border-bottom:1px solid var(--brd);}
.mem-bar .grow{flex:1;min-width:120px;}
.mem-head{padding:6px 8px;background:var(--bg2);border-bottom:1px solid var(--brd);display:flex;flex-direction:column;gap:3px;}
.mem-title{font-size:12px;font-weight:600;color:var(--type);font-family:var(--mono);}
.mem-sub{color:var(--fg-dim);font-size:12px;font-family:var(--mono);}
.mem-name{display:flex;align-items:center;gap:6px;flex-wrap:wrap;}
.mem-name .lab{color:var(--fg-dim);}
.mrow{display:flex;align-items:flex-start;border-bottom:1px solid var(--brd-light);min-height:24px;}
.mrow:hover{background:var(--bg2);}
.mrow .mn{width:42%;max-width:380px;min-width:120px;padding:4px 8px;font-family:var(--mono);font-size:12px;word-break:break-all;flex-shrink:0;}
.mrow .mn .d{color:var(--fg-mut);}
.mrow .mn.k-property{color:var(--prop);}
.mrow .mn.k-field{color:var(--field);}
.mrow .mn.k-method{color:var(--method);}
.mrow .mv{flex:1;display:flex;flex-direction:column;gap:3px;padding:3px 8px;min-width:0;}
.mrow .mline{display:flex;gap:4px;align-items:center;flex-wrap:wrap;}
.mrow .ty{color:var(--str);font-size:12px;font-family:var(--mono);}
.mrow .ev{color:var(--fg-mut);font-size:12px;font-family:var(--mono);}
.mrow .ev.ok{color:var(--fg);}
.mrow input[type=text],.mrow .inp{width:auto;min-width:80px;flex:1;max-width:340px;}
.mrow .sc{font-size:12px;color:var(--fg-mut);margin-left:4px;}
.hl-wrap{position:relative;flex:1;min-width:0;min-height:0;background:var(--bg);overflow:hidden;}
.hl-pre{position:absolute;top:0;left:0;right:0;bottom:0;margin:0;padding:10px;font-family:var(--mono);font-size:12px;line-height:18px;white-space:pre;overflow:hidden;color:var(--fg);pointer-events:none;tab-size:2;}
.ac-pop{position:absolute;z-index:60;background:var(--bg2);border:1px solid var(--brd);min-width:180px;max-width:420px;max-height:196px;overflow-y:auto;font-family:var(--mono);font-size:12px;box-shadow:0 4px 14px rgba(0,0,0,.6);display:none;}
.ac-pop.open{display:block;}
.ac-item{padding:2px 8px;display:flex;gap:8px;cursor:pointer;white-space:nowrap;align-items:baseline;}
.ac-item.sel{background:var(--sel);color:#fff;}
.ac-item .k{color:var(--fg-mut);font-size:12px;min-width:28px;}
.ac-item .d{color:var(--fg-mut);margin-left:auto;padding-left:10px;overflow:hidden;text-overflow:ellipsis;}
.ac-foot{padding:2px 8px;color:var(--fg-mut);font-size:12px;border-top:1px solid var(--brd);background:var(--bg);position:sticky;bottom:0;}
@media (max-width:860px){
  .mobile-only{display:inline-flex;}
  .sidebar{position:fixed;top:30px;left:0;bottom:0;width:84vw;max-width:340px;z-index:50;transform:translateX(-100%);box-shadow:4px 0 18px rgba(0,0,0,.7);}
  .sidebar.open{transform:translateX(0);}
  .sidebar-overlay.open{display:block;}
  .scene-mgr{flex-direction:column;}
  .hier{width:100%;border-right:none;border-bottom:1px solid var(--brd);max-height:42vh;}
  .insp{flex:1;}
  .srch{width:140px;}
  .btn{height:26px;padding:0 10px;}
  .row{flex-direction:column;align-items:stretch;}
  .lbl{width:100%;border-right:none;border-bottom:1px solid var(--brd-light);}
  .val{width:100%;}
  .mrow{flex-direction:column;}
  .mrow .mn{width:100%;max-width:none;padding-bottom:0;}
}
.ws-bar{background:var(--bg2);padding:4px 8px;border-bottom:1px solid var(--brd);display:flex;gap:5px;align-items:center;flex-wrap:wrap;}
.ws-title{font-weight:600;margin-right:2px;text-transform:uppercase;font-size:12px;letter-spacing:.5px;}
.ws-body{display:flex;flex:1;min-height:0;overflow:hidden;position:relative;}
.ws-side{width:230px;flex-shrink:0;border-right:1px solid var(--brd);display:flex;flex-direction:column;background:var(--bg2);min-height:0;}
.ws-stabs{display:flex;border-bottom:1px solid var(--brd);}
.ws-stab{flex:1;text-align:center;padding:5px 4px;cursor:pointer;color:var(--fg-dim);font-weight:500;border-bottom:2px solid transparent;user-select:none;}
.ws-stab:hover{color:var(--fg);}
.ws-stab.active{color:var(--fg);border-bottom-color:var(--sel2);background:var(--bg);}
.ws-pane{flex:1;display:flex;flex-direction:column;min-height:0;}
.ws-actions{display:flex;gap:2px;padding:3px 6px;border-bottom:1px solid var(--brd);align-items:center;}
.ws-actions .grow{flex:1;font-size:12px;color:var(--fg-mut);letter-spacing:.5px;text-transform:uppercase;}
.ws-tree{flex:1;overflow-y:auto;padding:2px 0;background:var(--bg);}
.ws-row{display:flex;align-items:center;gap:5px;padding:2px 6px;cursor:pointer;white-space:nowrap;user-select:none;height:20px;}
.ws-row:hover{background:var(--bg3);}
.ws-row.active{background:var(--sel);color:#fff;}
.ws-row .nm{flex:1;overflow:hidden;text-overflow:ellipsis;}
.ws-row .acts{display:none;gap:1px;}
.ws-row:hover .acts,.ws-row.active .acts{display:flex;}
.ws-ibtn{background:transparent;border:none;color:var(--fg-dim);cursor:pointer;padding:2px;border-radius:var(--rad-sm);display:inline-flex;align-items:center;justify-content:center;}
.ws-ibtn:hover{background:var(--bg4);color:var(--fg);}
#ws-folder{appearance:none;background:transparent;color:var(--fg-dim);border:0;border-bottom:1px solid var(--brd);text-align:left;padding:7px 9px;min-height:28px;overflow:hidden;text-overflow:ellipsis;white-space:nowrap;cursor:pointer}
#ws-folder:hover{background:var(--bg3);color:var(--fg)}
.ws-actions{flex-wrap:wrap}.ws-actions .grow{min-width:40px}
.ws-ibtn svg.ui_icon,.ws-ibtn .bnm-symbol{margin-right:0!important}
.ws-ibtn .ws-fallback{font-size:11px}.show_icons .ws-ibtn .ws-fallback{display:none}
.ws-row:focus-within .acts{display:flex}
.ws-main{flex:1;display:flex;flex-direction:column;min-width:0;min-height:0;}
.ws-tabs{display:flex;align-items:stretch;background:var(--bg2);border-bottom:1px solid var(--brd);min-height:26px;overflow-x:auto;}
.ws-tab{display:flex;align-items:center;gap:6px;padding:0 10px;border-right:1px solid var(--brd);cursor:pointer;color:var(--fg-dim);white-space:nowrap;font-size:12px;border-bottom:2px solid transparent;}
.ws-tab:hover{background:var(--bg3);color:var(--fg);}
.ws-tab.active{background:var(--bg);color:var(--fg);border-bottom-color:var(--sel2);}
.ws-tab .dirty{width:6px;height:6px;border-radius:50%;background:var(--mth);flex-shrink:0;}
.ws-edit{flex:1;display:flex;min-height:0;position:relative;background:var(--bg);}
.ws-gutter{margin:0;padding:10px 8px 10px 10px;min-width:42px;text-align:right;color:var(--fg-mut);background:var(--bg);border-right:1px solid var(--brd);font-family:var(--mono);font-size:12px;line-height:18px;overflow:hidden;user-select:none;}
#lua-editor{position:absolute;top:0;left:0;right:0;bottom:0;width:100%;height:100%;background:transparent;color:transparent;caret-color:var(--fg);border:none;padding:10px;font-family:var(--mono);font-size:12px;line-height:18px;resize:none;outline:none;tab-size:2;white-space:pre;overflow:auto;}
#lua-editor::selection{background:rgba(84,128,84,.45);color:transparent;}
.ws-empty{position:absolute;top:0;left:0;right:0;bottom:0;display:flex;align-items:center;justify-content:center;color:var(--fg-mut);background:var(--bg);z-index:5;}
.ws-out-hdr{display:flex;align-items:center;gap:6px;padding:2px 8px;background:var(--bg2);border-top:1px solid var(--brd);border-bottom:1px solid var(--brd);font-size:12px;color:var(--fg-dim);letter-spacing:.5px;text-transform:uppercase;}
#lua-output{height:30%;min-height:80px;background:var(--bg);color:var(--type);padding:6px 10px;margin:0;overflow:auto;font-family:var(--mono);font-size:12px;white-space:pre-wrap;}
.ws-zip-row{padding:6px 8px;border-bottom:1px solid var(--brd-light);display:flex;flex-direction:column;gap:4px;}
.ws-zip-name{font-weight:500;word-break:break-all;}
.ws-zip-meta{font-size:12px;color:var(--fg-mut);}
.ws-zip-btns{display:flex;gap:3px;}
.ws-hint{padding:6px 8px;font-size:12px;color:var(--fg-mut);line-height:1.5;word-break:break-all;}
.signal-stage{position:relative;display:flex;flex:1;min-height:0;align-items:center;justify-content:center;overflow:hidden;background:#000;outline:none;cursor:crosshair;}
.signal-stage:fullscreen{width:100vw;height:100vh;background:#000;}
.signal-stage canvas{display:block;width:100%;height:100%;object-fit:contain;background:#000;}
.signal-empty{position:absolute;inset:0;display:flex;align-items:center;justify-content:center;text-align:center;padding:24px;color:#aaa;pointer-events:none;line-height:1.8;}
.signal-hud{position:absolute;top:10px;left:10px;right:10px;display:flex;align-items:center;gap:6px;flex-wrap:wrap;padding:6px;background:rgba(12,12,12,.78);border:1px solid rgba(255,255,255,.14);z-index:3;}
.signal-hud .signal-status{flex:1;min-width:120px;color:#bbb;font-family:var(--mono);font-size:12px;}
.signal-stage.signal-locked{cursor:none;}
.ws-dialog-msg{padding:10px 12px;line-height:1.5;color:var(--fg);}
.ws-dialog-foot{display:flex;justify-content:flex-end;gap:5px;padding:8px 10px;border-top:1px solid var(--brd);}
@media (max-width:860px){
  .ws-side{position:absolute;top:0;bottom:0;left:0;width:80%;max-width:290px;z-index:30;transform:translateX(-102%);}
  .ws-side.show{transform:none;box-shadow:0 0 24px rgba(0,0,0,.7);}
}
@media (min-width:861px){.ws-toggle{display:none;}}
body{height:100dvh;font-size:13px}
button,input,select,textarea{font:inherit}
input[type=checkbox]{accent-color:var(--sel2);width:16px;height:16px;flex-shrink:0}
button:focus-visible,input:focus-visible,select:focus-visible,[tabindex]:focus-visible,summary:focus-visible{outline:2px solid var(--sel2);outline-offset:-2px}
.btn,.srch,.inp,.seg button,.chip,.ws-ibtn,.ws-tab,.ws-stab,.tab,.side-tab,.ws-toggle{height:auto;min-height:var(--hit);font-size:13px;flex-shrink:0}
.inp,.srch{flex-shrink:1;min-width:0;background:#141414}
.btn-ic,.ws-ibtn{min-width:var(--hit)}
.btn:disabled{opacity:.55}
.btn-red,.btn-freeze{color:#cfcfcf;border-color:#5f5f5f;background:#323232}
.btn-freeze.active,.btn-red:hover{background:#575757;color:white}
.btn-grn{color:#e3e3e3}
.toolbar{padding:6px 10px;flex:none;min-height:44px;background:#171717}
.brand{font-size:15px;text-transform:none;letter-spacing:0;white-space:nowrap;margin-right:8px}
.brand>.i{color:var(--sel2);width:19px;height:19px;margin-right:6px}
.badge{font-size:12px;margin-left:6px;text-transform:none}
.export{position:relative;margin-left:6px}
.export summary{display:flex;cursor:pointer;align-items:center;padding:0 12px;min-height:var(--hit);border:1px solid var(--brd);background:var(--bg2)}
.export summary::after{content:"";border:4px solid transparent;border-top-color:var(--fg-dim);margin:5px 0 0 10px}
.export summary::-webkit-details-marker{display:none}
.export>div{position:absolute;top:100%;right:0;width:220px;background:var(--bg2);border:1px solid var(--brd);padding:8px;display:grid;grid-gap:6px}
.export .dump-advanced-toggle{display:flex;align-items:center;min-height:var(--hit);font-size:13px}
.sidebar{width:var(--asm);min-width:212px}
.sidebar.hidden{display:none}
.workspace,.main-area,.panel,.hier,.tree-wrap,.insp,.ws-tree{min-height:0}
.panel,.tree-wrap,.insp,.ws-tree,.modal-body,.tabs,.ws-bar,.ws-stabs{overscroll-behavior:contain}
.tabs,.side-hdr,.ws-stabs,.ws-bar,.ws-tabs{flex-shrink:0}
.tabs,.ws-bar,.ws-stabs{scrollbar-width:thin;overflow-x:auto;flex-wrap:nowrap}
.tabs::-webkit-scrollbar,.ws-stabs::-webkit-scrollbar,.ws-bar::-webkit-scrollbar{height:4px}
.tabs,.side-hdr{background:var(--bg2)}
.tab,.side-tab,.ws-stab{border-radius:0;border-right:1px solid var(--brd-light);min-height:38px;display:inline-flex;align-items:center;justify-content:center;white-space:nowrap}
.tab .i,.side-tab .i,.btn .i{margin-right:3px}
.tab.active,.side-tab.active,.ws-stab.active,.ws-tab.active{color:var(--sel2);border-bottom-color:var(--sel2)}
.tree-nc,.ws-row,.sr-row{height:var(--row);font-size:13px}
.tree-nc.active,.ws-row.active{box-shadow:inset 3px 0 var(--sel2)}
.tree-nc .arr{flex:none;width:22px;height:100%}
.tree-nc .arr.open{transform:none}
.tree-nc .arr.open svg{transform:rotate(90deg)}
.tree-nc span:last-child{text-overflow:ellipsis;overflow:hidden}
.hier{width:clamp(320px,28vw,440px);overflow:auto}
.hier-title-row{flex-wrap:wrap}
.hier-title,.ws-title{font-size:13px;text-transform:none;letter-spacing:0}
.hier-hdr,.side-tools{padding:8px;display:grid;grid-gap:6px;grid-template-columns:minmax(0,1fr)}
.hier-btns{display:flex;flex-wrap:nowrap}
.hier-btns button{flex:1;padding:0 6px}
#scene-error:empty{display:none}
#scene-error{color:#c7c7c7}
#scene-tree{padding:0}
#scene-insp,#ctrl-insp{min-height:0}
.insp-hdr,.mem-bar,.modal-hdr,.comp-hdr,.val{flex-wrap:wrap;min-height:36px}
.insp-hdr .inp{flex:1;min-width:98px}
.comp-hdr,.mem-title,.lbl,.val,.code-view,.ws-hint,.side-tools .hint,.modal-hdr{font-size:13px;letter-spacing:0;text-transform:none}
.hint,.ws-hint{line-height:1.55}
.comp{margin:8px;border:1px solid var(--brd)}
.row{min-height:34px}
.row:hover,.calls-row:hover{background:#262626}
.lbl{color:var(--type);padding:6px 10px;overflow-wrap:anywhere}
.val{font-family:var(--mono)}
.code-view{tab-size:4}
.code-view *{font-family:inherit}
.code-view .mem-bar{font-family:Arial,sans-serif}
.empty-pane{padding:18px;color:var(--fg-dim);white-space:normal;line-height:1.65}
.pane-heading,.back-pane{display:flex;align-items:center;justify-content:space-between;padding:8px 12px;color:var(--fg-dim);font-weight:600;background:var(--bg2);border-bottom:1px solid var(--brd)}
.back-pane{display:none}
#pnl-loops,#pnl-mgr,#pnl-info{overflow-wrap:anywhere}
#pnl-loops>div,#pnl-mgr>div,#pnl-info>div,#pnl-ftrack>div:first-child,#pnl-calls>div:first-child{flex-shrink:0}
#pnl-mgr label,#pnl-info b{font-size:14px}
#pnl-mgr label{padding:8px}
#pnl-mgr .badge{color:var(--type)}
#pnl-mgr>div,#pnl-info>div{margin-bottom:6px}
#pnl-info>div:nth-child(3){display:grid!important;grid-template-columns:repeat(auto-fit,minmax(170px,1fr));grid-gap:1px;background:var(--brd)}
#pnl-info>div:nth-child(3)>div{min-width:0!important;border:none!important}
#runtime-info-methods{content-visibility:auto}
#pnl-calls>div:nth-child(2){background:var(--bg2);min-height:42px}
#calls-log{min-height:128px}
.calls-row{font-size:13px;align-items:center;overflow:auto;line-height:1.5}
.calls-row .cr-a{white-space:nowrap}
.calls-row .cr-c,.calls-row .cr-f{cursor:pointer}
.ws-stabs{display:flex}
.ws-side{width:clamp(250px,25vw,390px)}
.ws-stab{flex:1 0 auto;padding:0 8px}
.ws-bar>*{margin-right:4px}
.ws-tab{font:13px var(--mono)}
#lua-output,.ws-dialog-msg,.ws-out-hdr{font-size:13px}
.ws-out-hdr{color:var(--fg-dim);text-transform:none}
#lua-output{background:#131313}
#pnl-lua #lua-editor,#lua-hl,.ws-gutter{font:14px/21px var(--mono);tab-size:4;font-variant-ligatures:none}
.modal-box{max-height:90vh;overflow:auto;box-shadow:0 12px 32px #0006}
.modal-hdr{padding:8px 12px;flex:none}
.modal-hdr>div{flex-wrap:wrap}
.modal-overlay{background:rgba(6,9,12,.64)}
.signal-hud{top:0;left:0;right:0;background:#191c1feb;border:0;border-bottom:1px solid var(--brd);border-radius:0}
.signal-hud .signal-status{color:var(--type);font-size:13px}
.signal-locked .signal-hud{pointer-events:none}
.signal-stage:fullscreen .signal-hud{opacity:.8}
.signal-empty{padding:80px 20px 20px;font-size:14px}
@media(min-width:861px){
 .sidebar{resize:horizontal;max-width:45vw}
 #pnl-scene .hier,#pnl-ctrl .hier{resize:horizontal;max-width:60%;min-width:240px}
 .toolbar .srch{width:clamp(260px,36vw,560px)}
 .desktop-menu{display:inline-flex}
}
@media(max-width:860px){
 :root{--hit:44px;--row:44px}
 body{font-size:14px}
 .toolbar{padding:4px;gap:4px}
 .brand .badge,.ws-title,.desktop-menu,.pane-heading{display:none}
 .brand{margin:0 4px;font-size:14px}
 .toolbar .srch{flex:1;width:70px}
 .toolbar>span{display:none}
 .export summary{padding:0 8px}
 .sidebar{top:0;width:94vw;max-width:400px;visibility:hidden}
 .sidebar.open{visibility:visible}
 .tab,.side-tab,.ws-stab,.ws-tab,.chip,.comp-hdr{min-height:44px;font-size:14px}
 .tab{padding:0 14px}
 .sidebar .tree-nc .arr,#scene-tree .tree-nc .arr{width:40px}
 .hier{width:100%!important;max-height:none;flex:1}
 .hier-btns{width:100%}
 .hier-hdr{grid-gap:4px;padding:6px}
 .hier-title{display:none}
 .hier-title-row{gap:0}
 .hier-btns button{min-width:44px;margin-right:2px}
 .hier-btns button:last-child{flex:0 0 44px}
 .inp,.srch{font-size:16px}
 .scene-mgr:not(.viewing) .insp,.scene-mgr.viewing .hier{display:none}
 .back-pane{display:flex;width:100%;position:sticky;top:0;z-index:6;border:0;height:44px;color:var(--sel2);flex:none}
 .insp-hdr{position:static}
 .comp-hdr{overflow-wrap:anywhere;padding:4px 8px}
 .comp-hdr span{min-width:0;word-break:break-word}
 .comp{margin:4px}
 .val{min-height:44px}
 .val input{flex:1;min-width:48px}
 .ws-side{width:100%;max-width:none;visibility:hidden}
 .ws-side.show{visibility:visible}
 .ws-row .acts{display:flex}
 .ws-row .acts .ws-ibtn{min-width:36px}
 .ws-toggle{position:sticky;left:0;z-index:3}
 .ws-toggle,.ws-toggle:hover{background:var(--bg2)}
 .ws-bar{padding:4px}
 .ws-body{min-height:180px}
 .ws-edit{min-height:90px}
 #lua-output{min-height:64px}
 .signal-hud{flex-wrap:wrap;max-width:100%;padding:6px}
 .signal-hud>*{flex-shrink:0}
 .signal-hud .signal-status{flex:1 0 100%;min-width:0;overflow-wrap:anywhere}
 .signal-hud .btn,.signal-hud select{min-height:32px;max-height:none}
 .signal-empty{left:0;right:0;top:0;bottom:0}
 #pnl-calls>div:first-child,#pnl-calls>div:nth-child(2){flex-wrap:nowrap!important;overflow:auto;flex-shrink:0}
 #pnl-calls>div>*{white-space:nowrap;flex-shrink:0;margin-right:4px}
 #calls-status{flex:none!important}
 #pnl-ftrack>div:first-child{padding:6px!important}
 .modal-box{max-width:100vw!important;width:100%!important;max-height:96vh}
 .modal-overlay{align-items:flex-end}
 .modal-hdr button,.btn-ic{min-width:44px}
 .mem-bar{flex-wrap:wrap}
 .chip,.seg button{padding:0 10px}
}
@media(max-height:500px){
 .hier-hdr,.side-tools{max-height:40vh;overflow:auto}
 .tree-wrap{min-height:76px}
}
.scene-mgr:not(.viewing) .back-pane{display:none}
.tree-nc .arr svg{width:14px;height:14px}
.ws-bar .btn,.hier-btns .btn,.val .btn{gap:2px}
#pnl-mgr label,#pnl-info .btn,.insp-hdr .btn,.val .btn{margin-left:4px}
#pnl-mgr input+label{margin-right:12px}
#pnl-info>div,#pnl-mgr>div{line-height:1.55}
@media(max-width:860px){.val button,.insp-hdr button,.comp-hdr button{min-width:44px}.btn.btn-ic{min-width:44px}.insp-hdr input.inp{font-size:16px}}
:root {
 --bg_panel:#1c1c1c;--bg_titlebar:#0f0f0f;--bg_inspector:#171717;--bg_console_code:#1e1e1e;
 --bg_log_row_a:#0e0e0e;--bg_log_row_b:#111111;--bg_log_bar:#121212;--bg_section_header:#2b2b2b;
 --bg_input_default:#141414;--bg_input_dropdown:#111111;--bg_input_readonly:#080808;--bg_input_filter:#0f0f0f;--bg_input_search_panel:#151515;
 --btn_default:#404040;--btn_default_alt:#3d3d3d;--btn_light:#545454;--btn_dark:#333333;--btn_active:#336647;--btn_compile:#548054;
 --btn_green_tint:#384738;--btn_toggle_on:#334533;--btn_close_all:#4d3333;--btn_minimize:#54524f;--tab_gameobject:#212121;
 --tab_component:#263826;--select_highlight:#2d4b50;--scroll_thumb:#333333;--scroll_track:#121212;--gap:#000000;
 --text_main:#ffffff;--text_tree:#aaaaaa;--text_dim:#5b5b5b;--text_label:#808080;--text_hint:#727272;--text_log:#c1c1c1;
 --text_log_line_number:#636363;--text_popup:#b0b0b0;--text_popup_footer:#777777;--c_class_property:#2df7b2;--c_field:#c266ff;
 --c_method:#ff8000;--c_value_type:#0fba3a;--c_code_keyword:#549cd4;--c_code_string:#c98552;--c_close_x:#c20f0f;
 --bg:var(--bg_panel);--bg2:var(--bg_inspector);--bg3:var(--bg_section_header);--bg4:var(--btn_default);
 --sel:var(--btn_toggle_on);--sel-hover:var(--btn_default);--sel2:var(--text_main);--fg:white;--fg-dim:#aaa;--fg-mut:#808080;
 --brd:#000;--mono:Consolas,"Liberation Mono","DejaVu Sans Mono",monospace;--ui:Arial,"Liberation Sans",Helvetica,sans-serif;
 --kw:var(--c_code_keyword);--type:var(--c_class_property);--mth:var(--c_method);--fld:var(--c_field);
}
*,*::before,*::after{border-radius:0!important;box-shadow:none!important;text-shadow:none!important;transition:none!important;animation:none!important;letter-spacing:normal!important;font-weight:400!important;font-size:var(--ui_size,13px)!important;background-image:none!important;backdrop-filter:none!important}
body,body *{font-family:var(--ui)!important}
body pre,body pre *,body code,body textarea,body .mono,#ue_log,#ue_log *{font-family:var(--mono)!important}
::-webkit-scrollbar{width:12px!important;height:12px!important}
::-webkit-scrollbar-thumb{background:var(--scroll_thumb)!important;border:0!important}
::-webkit-scrollbar-track,::-webkit-scrollbar-corner{background:var(--scroll_track)!important}
::-webkit-scrollbar-button,svg,.ico,.pulse-dot,.toolbar,.tabs,#app-sidebar,#pnl-scene .back-pane,.hier-title-row,.ue [hidden],#ue_menu[hidden],.ue.fold>:not(.ue_title){display:none!important}
body,.workspace,.main-area,#pnl-scene{background:black!important;padding:0!important;margin:0!important;border:0!important;width:100%!important;max-width:none!important;height:100%!important;min-height:0!important}
body.other .main-area{padding-top:34px!important}
#ue_return{position:fixed;left:0;top:0;width:100%;height:34px;display:none;background:var(--bg_titlebar);align-items:center;gap:6px;z-index:20}
.other #ue_return{display:flex}
body.other.browse #app-sidebar{display:flex!important;position:absolute;inset:34px auto 0 0;z-index:30;width:min(410px,100vw);height:auto;transform:none}
#pnl-scene .scene-mgr{display:grid!important;grid-template-columns: minmax(270px,415fr) minmax(620px,930fr) minmax(650px,900fr) minmax(335px,510fr);grid-template-rows:100%;gap:2px;background:black;overflow:auto!important;padding:2px;height:100%;width:100%;align-items:start}
.ue,#pnl-scene .ue.hier,#pnl-scene .ue.insp{display:flex!important;flex-direction:column;position:relative;inset:auto;width:100%!important;min-width:0!important;max-width:none!important;height:100%;overflow:hidden;background:var(--bg_panel);border:1px solid #000;padding:0;gap:0;color:white;line-height:20px;transform:none}
#pnl-scene .ue.insp{background:var(--bg_inspector)}
.ue.fold{height:34px!important}
.ue *{box-sizing:border-box;min-width:0}
.ue_title,.ue_line,.ue_strip,.ue_row,.ue_tabs,.ue_bar{display:flex;align-items:center;gap:5px;padding:0 5px;flex-shrink:0;white-space:nowrap}
.ue_title{height:34px;background:var(--bg_titlebar);padding:0 6px;cursor:default}
.ue_title span,.ue_grow,.ue_line input:not([type=checkbox]),.ue_line select,.ue_tabs button,.ue_line .ue_fill{flex:1}
.ue_line{height:30px}
.ue_tabs{gap:0;padding:2px 4px 3px}
.ue_strip{height:25px;background:var(--bg_section_header)}
.ue button,.ue select,.ue input,.ue #sceneSearch,#ue_menu button,#ue_return button,body .btn{font:400 14px/20px var(--ui);height:22px;min-height:22px;max-height:22px;white-space:nowrap;overflow:hidden;text-overflow:ellipsis;margin:0;padding:0 7px;border:1px solid #111;color:white;background:var(--btn_default);cursor:pointer;outline:none}
.ue button{flex-shrink:0}
.ue input,.ue #sceneSearch{background:var(--bg_input_default);padding:0 3px;cursor:text;width:auto}
.ue select{background:var(--bg_input_dropdown);padding:0 3px}
.ue input:read-only:not([type=checkbox]){background:var(--bg_input_readonly)}
.ue input::placeholder,.ue .dim{color:var(--text_dim)}
.ue .label{color:var(--text_label)}
.ue .minimize{width:24px;padding:0;background:var(--btn_minimize)}
.ue .on{background:var(--btn_active)}
.ue .light{background:var(--btn_light)}
.ue .dark{background:var(--btn_dark)}
.ue .tint{background:var(--btn_green_tint)}
.ue .close_all{background:var(--btn_close_all)}
.ue .compile{background:var(--btn_compile);width:125px}
.ue .scope_on{background:var(--btn_toggle_on)}
.ue label{display:flex;gap:5px;align-items:center}
.ue input[type=checkbox]{appearance:none;-webkit-appearance:none;display:inline-block;width:17px;min-width:17px;height:17px;min-height:17px;padding:0;border:1px solid #000;background:#111;cursor:pointer}
.ue input[type=checkbox]:checked{background:var(--check,#384738)}
.ue .prop{color:var(--c_class_property);--check:#27483f}
.ue .field{color:var(--c_field);--check:#552e6f}
.ue .method{color:var(--c_method);--check:#6f3903}
.ue .value{color:var(--c_value_type)}
.ue .tree_text{color:var(--text_tree)}
.ue i{color:var(--text_hint);font-style:italic}
.ue_scroll,.ue #scene-tree{flex:1;overflow-y:scroll;overflow-x:auto;min-height:0;background:transparent;padding:0 4px;border:0}
.ue #scene-tree .tree-nc,.ue_row{display:flex;align-items:center;height:25px;min-height:25px;line-height:25px;padding:0 2px;gap:4px;white-space:nowrap;cursor:pointer;background:transparent;color:var(--text_tree);border:0}
.ue #scene-tree .arr{display:inline-block;transform:none;width:14px;color:var(--text_tree);opacity:1}
.ue #scene-tree .tree-nc.active{background:var(--select_highlight)}
.ue .hier-hdr{background:none;padding:0 5px 5px;border:0;display:block}
.ue #sceneSearch{width:100%;display:block}
.ue_search .ue_line>span{width:114px}
.ue_search input{background:var(--bg_input_search_panel)}
.ue_search{position:relative}
.ue_search .ue_row{gap:0}
.ue_pop{position:absolute;background:var(--bg_panel);border:1px solid black;z-index:5;overflow:auto;max-height:225px;color:var(--text_popup)}
.ue_pop>div{height:25px;line-height:25px;padding:0 6px;cursor:pointer;white-space:nowrap}
.ue_pop .picked{background:var(--select_highlight)}
.ue_pop footer{height:22px;background:var(--bg_section_header);color:var(--text_popup_footer);padding:0 3px}
.ue_chips{overflow-x:auto;display:flex;gap:4px;padding:2px 4px;min-height:29px;flex:none}
.ue_chips button{width:200px;text-align:left;background:var(--tab_gameobject)}
.ue_chips .selected{background:var(--tab_component)}
.ue_chips span{float:right;color:var(--c_close_x)}
#ue_filter{background:var(--bg_input_filter)}
#ue_scope{gap:10px;height:33px}
#ue_scope button{min-width:60px}
#ue_members{padding:0 5px}
.ue_member{display:grid;grid-template-columns:48% 52%;align-items:center;min-height:34px;border-bottom:1px solid #111;background:var(--bg_inspector);padding:0 4px}
.ue_member:nth-child(even){background:var(--bg_panel)}
.ue_member>div{display:flex;gap:5px;align-items:center;white-space:nowrap;overflow:auto}
.ue_member>span{overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
.ue_member input:not([type=checkbox]){width:115px}
.ue_member button{min-width:75px}
.ue_member>div::-webkit-scrollbar{height:3px!important}
.ue_code{position:relative;flex:1;min-height:0;background:var(--bg_console_code);margin:0 4px}
.ue_code pre,.ue_code textarea{position:absolute;inset:0;top:0;left:0;width:100%;height:100%;padding:5px;margin:0;overflow:scroll;white-space:pre;line-height:18px;border:0;outline:0;resize:none;background:none;tab-size:4;color:white}
.ue_code textarea{color:transparent;caret-color:white}
.ue_code pre span{color:var(--c_code_keyword)}
.ue_code pre .c-st{color:var(--c_code_string)}
.ue_code pre .c-op,.ue_code pre .c-nm{color:white}
.ue_bar{height:34px;padding:0 12px;gap:7px;overflow-x:auto}
.ue_bar .light{min-width:75px}
.ue_log_box{display:flex;flex-direction:column;height:35%;border-top:2px solid black}
.ue_log_box.fold{height:34px}
.ue_log_box.fold>:not(.ue_title){display:none}
#ue_log{background:var(--bg_log_row_a);padding:0;color:var(--text_log);counter-reset:line}
#ue_log div{height:20px;white-space:pre;counter-increment:line}
#ue_log div:nth-child(even){background:var(--bg_log_row_b)}
#ue_log div:before{content:counter(line);display:inline-block;width:43px;padding-left:6px;color:var(--text_log_line_number)}
.ue_log_box .ue_bar{background:var(--bg_log_bar)}
#ue_menu{position:fixed;z-index:9999;background:var(--bg_panel);padding:4px;border:1px solid black;width:190px;max-height:85vh;overflow:auto}
#ue_menu button{display:block;width:100%;text-align:left;margin-bottom:1px}
.ue button:active,#ue_menu button:active{background:var(--btn_active)}
@media(max-width:900px){#pnl-scene .scene-mgr{grid-template-columns:96vw 96vw 96vw 96vw;scroll-snap-type:x mandatory}.ue{scroll-snap-align:start}.ue_line,.ue_bar{overflow:auto}.ue_member{grid-template-columns:43% 57%}.ue_member>div{flex-wrap:wrap}.ue_search .ue_line>span{width:105px}.ue .compile{width:88px}.ue_line::-webkit-scrollbar,.ue_bar::-webkit-scrollbar{height:2px!important}}
#pnl-scene .scene-mgr{height:100vh!important;grid-template-rows:minmax(0,1fr);grid-gap:2px;max-height:100vh;flex:none}
#pnl-scene .scene-mgr>.ue{height:calc(100vh - 4px)!important;max-height:none;min-height:0;resize:none}
#pnl-scene .scene-mgr>.ue.fold{height:36px!important}
.ue_log_box{flex:none;height:35%;min-height:0}
.ue_code,#ue_members,#ue_log,.ue_scroll,.ue #scene-tree{min-height:0;flex:1 1 0px}
.ue .ue_title,.ue .ue_line,.ue .ue_bar,.ue .ue_member>div,.ue label,.ue_chips,#ue_scope{gap:0}
.ue .ue_title>*+*,.ue .ue_line>*+*,.ue .ue_bar>*+*,.ue .ue_member>div>*+*,.ue_chips>*+*{margin-left:5px}
.ue label input[type=checkbox]{margin-right:5px}
.ue .ue_bar label,.ue #ue_scope label{margin-left:16px}
.ue #ue_scope button{width:70px}
.ue .ue_line #ue_filter{margin-right:25px}
.ue .ue_line #ue_go{margin-right:22px;min-width:155px}
.ue .ue_line #ue_id{min-width:76px}
.ue .ue_line{height:31px}
.ue .ue_title{padding:0 6px}
.ue #scene-tree .tree-nc .arr{font-family:"DejaVu Sans",Arial,sans-serif!important;line-height:25px;width:16px;color:#aaa}
.ue_member{grid-template-columns:42% 58%;min-height:30px}
.ue_member>div.ue_eval{align-items:flex-start;flex-direction:column;justify-content:center;min-height:56px}
.ue_member .ue_eval>i{margin:2px 0}
.ue_member .ue_eval button{min-width:94px}
.ue_member button{min-width:70px}
.ue_pop#ue_classes{min-height:196px}
#ue_classes>.picked{background:var(--bg_panel)}
.ue_pop>div{height:25px}
.ue #ue_classes>.picked:not(:only-child){background:var(--select_highlight)}
.ue .ue_pop footer{position:sticky;bottom:0}
.ue_search .ue_line{height:31px}
.ue_log_box .ue_bar{padding-left:6px}
.ue_log_box .light{min-width:60px}
.ue_bar select{min-width:95px}
.ue_bar label{flex-shrink:0}
.ue .ue_code pre{overflow:hidden}
.ue .ue_code textarea{padding:5px}
.ue .ue_line input:focus,.ue #sceneSearch:focus{border-color:var(--scroll_thumb)}
.ue .ue_chips .selected span{padding-left:6px}
.ue .ue_chips button{padding-left:4px}
.ue .ue_line .label{flex-shrink:0}
.ue #ue_info{flex-shrink:0}
.ue .ue_line>select,.ue .ue_line>input{min-width:45px}
.ue_search .ue_line>span{flex:none}
.ue .ue_tabs{height:28px}
.ue .ue_line #ue_name{margin-right:3px}
.ue .ue_line #ue_id{min-width:100px}
.ue .ue_line #ue_filter{margin-right:30px}
.ue .ue_line .tint{min-width:170px;margin-right:9px}
.ue .ue_line #ue_go{margin-right:25px}
.ue .ue_line#ue_scope{height:40px;padding-left:9px}
#ue_scope .label{margin-right:14px}
.ue #ue_scope label:first-of-type{margin-left:28px}
.ue .ue_line .label,.ue .ue_line .prop{padding-right:3px}
.ue_member .value{min-width:42px}
.ue_member>div>i{max-width:100%;overflow:hidden;text-overflow:ellipsis}
.ue_member .tint{min-width:60px}
.ue_member input[type=checkbox]{margin-right:3px}
.ue .ue_member input:not([type=checkbox]){width:135px}
.ue_member .tree_text+.tint{margin-left:16px}
.ue_member .dark{min-width:70px}
.ue .ue_title .close_all{min-width:78px}
.ue_search .ue_line>span{width:116px}
.ue_search .ue_row{height:24px;min-height:24px}
.ue .ue_log_box .ue_bar{height:30px}
.ue #ue_log div{height:25px;line-height:25px}
.ue #ue_log div:before{width:34px}
.ue_bar select,.ue_line select{color:white}
.ue .ue_chips button{height:24px;max-height:24px}
.ue .ue_member .prop,.ue .ue_row .prop{padding:0}
.ue .ue_member .value .tree_text{color:var(--text_tree)}
.ue #ue_results{padding-top:2px}
.ue .ue_bar .compile{margin-right:1px}
.ue .ue_bar .light{margin-right:2px}
.ue .ue_bar label{margin-left:14px}
.ue .ue_title span{cursor:pointer}
.ue .ue_title+div.ue_chips:empty{display:none}
.ue .ue_member div.ue_eval{overflow:hidden}
.ue .ue_member button{cursor:pointer}
body .btn:empty:after{content:attr(title)}
body .btn:empty{width:auto}
body .btn-ic,body .ws-ibtn{width:auto!important}
.ue .ue_title .minimize{height:24px;max-height:24px}
@media(max-width:900px){.ue .ue_line #ue_id{min-width:55px}.ue .ue_line #ue_go{min-width:130px;margin-right:0}.ue .ue_line #ue_filter{margin-right:0}.ue .ue_line .tint{min-width:148px}.ue .ue_line .label{padding:0}.ue .ue_member input:not([type=checkbox]){width:88px}.ue .ue_line#ue_scope{overflow-x:auto}.ue .ue_member{min-height:35px}}
#pnl-scanner [hidden]{display:none!important}
#pnl-scanner .btn{max-height:none;height:auto;min-height:34px}
.scan_controls,.scan_results_bar,.calls_controls{display:flex;flex-wrap:wrap;gap:8px;align-items:center}
.scan_controls{padding-bottom:8px;border-bottom:1px solid var(--brd)}
.scan_controls label,.calls_controls label{display:flex;gap:5px;align-items:center}
.scan_controls #scan-value{width: min(100%,240px)}
.scan_results_bar input{flex:1;min-width:140px}
#scan-list{overflow:auto;min-height:120px;flex:1}
.scan_row.btn{display:block;width:100%;text-align:left;white-space:normal;overflow-wrap:anywhere;padding:9px;margin-bottom:4px}
.scan_meta{font:12px var(--mono);color:var(--fg-dim);margin-top:5px}
.calls_coverage{color:var(--fg-dim);font-size:12px;line-height:1.45}
.calls_coverage{padding:5px 12px;border-bottom:1px solid var(--brd)}
#calls-feed[data-stale]{color:var(--org,#ff9a42)}
#pnl-scanner input,#pnl-scanner select{background:var(--bg3);color:var(--fg);border:1px solid var(--brd);padding:6px;min-width:0;max-width:100%}
#pnl-calls{height:100%;max-height:100%;min-height:0;overflow:hidden}
#calls-log{min-height:0;max-height:calc(100vh - 118px);overflow-anchor:none}
#calls-log .calls-row{height:32px}
@media(max-width:860px){#calls-log .calls-row{height:48px}}
body .main-area{padding-bottom:36px!important}
body .main-area>.tabs{display:flex!important;position:fixed;bottom:0;left:0;width:100%;height:36px;z-index:35;overflow:auto;background:#111;align-items:center;padding:2px;gap:2px}
.main-area>.tabs .tab{flex:1 0 auto;min-width:76px;background:#404040;color:white;border:1px solid black;height:28px;min-height:28px;padding:0 10px}
.main-area>.tabs .tab.active{background:#336647}
.main-area>.tabs .tab:after{display:none}
.main-area>.tabs::-webkit-scrollbar{height:4px!important}
#pnl-scene .scene-mgr{height:100%!important;max-height:100%}
#pnl-scene .scene-mgr>.ue{height:100%!important}
#pnl-scene .scene-mgr>.ue.fold{height:36px!important}
html{height:100%;overflow:hidden}
body{height:100vh!important;height:100dvh!important}
#pnl-scene .scene-mgr{flex:1 1 0;min-height:0;grid-template-columns:minmax(314px,415fr) minmax(0,930fr) minmax(0,900fr) minmax(290px,510fr)}
#pnl-scene .ue .ue_line,#pnl-scene .ue .ue_bar{overflow:auto}
.ue .ue_line::-webkit-scrollbar,.ue .ue_bar::-webkit-scrollbar{height:3px!important}
.ue .ue_bar{flex-wrap:wrap;height:auto;min-height:34px;padding:4px;row-gap:4px}
.ue .ue_bar label{margin-left:7px}
.ue .ue_line #ue_id{min-width:45px}
.ue .ue_line #ue_go{margin-right:5px}
.ue .ue_line #ue_filter{margin-right:0}
.ue .ue_line #ue_scene_live.on{background:var(--btn_active)}
#scene-error{white-space:normal;display:block;padding:4px}
#scene-error:empty{display:none}
#scene-error button{display:block;margin:4px 0}
#scene-reference:not(:empty){padding:4px 8px;color:var(--fg-dim);white-space:normal}
@media(max-width:1500px) and (min-width:901px){
 #pnl-scene .scene-mgr{grid-template-columns:minmax(318px,1fr) minmax(0,2fr);grid-template-rows:55fr 45fr}
 #pnl-scene .ue_search{grid-area:2/1}
 #pnl-scene .ue_log_box{min-height:100px}
}
@media(max-width:900px){
 #pnl-scene .scene-mgr{grid-template-columns:repeat(4,100%);grid-template-rows:minmax(0,1fr)}
 .ue .ue_title,.ue .ue_line,.ue .ue_tabs{height:auto;min-height:44px}
 .ue button,.ue input:not([type=checkbox]),.ue select,.ue #sceneSearch,.ue .ue_title .minimize,.ue .ue_chips button,#ue_menu button,.main-area>.tabs .tab,.main-area>.tabs .btn{min-height:44px;max-height:none;min-width:44px}
 .ue .ue_line,.ue .ue_tabs{flex-wrap:wrap;row-gap:4px}
 .ue .ue_title{flex:none}
 .ue .ue_title .minimize{width:44px}
 #pnl-scene .scene-mgr>.ue.fold,.ue_log_box.fold{height:46px!important}
 .ue .ue_member input[type=checkbox]{min-height:17px}
 .ue .ue_bar{flex-wrap:nowrap;min-height:53px}
 .ue .ue_line #ue_name,.ue .ue_line #ue_filter{min-width:140px}
 .ue #ue_info{max-height:42%;overflow:auto}
 body .main-area{padding-bottom:52px!important}
 body .main-area>.tabs{height:52px}
}
@font-face{font-family:"Explorer Sans";src:url(data:font/woff;base64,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) format("woff");font-weight:400;font-display:swap}
:root{--ui:"Explorer Sans",Arial,sans-serif;--prop:#2df7b2;--method:#ff8000;--field:#c266ff}
.show_icons svg.ui_icon{display:inline-block!important;width:15px;height:15px;flex-shrink:0;vertical-align:-3px;margin-right:5px;pointer-events:none}
#pnl-settings{padding:10px;overflow:auto}
.paged_tools{display:flex;align-items:center;gap:6px;flex-wrap:wrap}
.paged_tools[hidden]{display:none}
.paged_tools input{flex:1;min-width:120px}
.runtime_info_row{display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:10px;padding:5px 8px;border-bottom:1px solid var(--brd);font:12px var(--mono);overflow-wrap:anywhere}
.loop_target{display:block;color:var(--fg-dim);overflow-wrap:anywhere;font-size:11px}
@media(max-width:650px){#pnl-info .btn,#pnl-settings button,#pnl-settings input:not([type=checkbox]),#pnl-settings select{min-height:44px;max-height:none}}
#highlight_preferences{background:var(--bg_inspector);width:min(100%,500px);border:1px solid black;margin-top:12px}
#highlight_preferences label{display:flex;align-items:center;justify-content:space-between;padding:8px;gap:8px;min-height:44px;border-bottom:1px solid #111}
#highlight_preferences input{width:45%;min-width:0;background:#111;color:white;border:1px solid #333;padding:5px 8px;min-height:32px}
#highlight_preferences input[type=color]{padding:2px;height:34px;cursor:pointer}
#highlight_preferences .highlight_actions{display:flex;gap:8px;flex-wrap:wrap;padding:8px}
#highlight_preferences output,#highlight_preferences p{display:block;padding:8px;color:var(--fg-mut);overflow-wrap:anywhere}
#ue_editor,#lua-editor{color:var(--fg);font-variant-ligatures:none}
#ue_editor.code_painted,#lua-editor.code_painted{color:transparent}
#ue_editor.code_painted::selection,#lua-editor.code_painted::selection{background:rgba(84,128,84,.45);color:transparent}
#lua-editor:not(.code_painted)::selection{color:var(--fg)}
#ue_highlight,#lua-hl{pointer-events:none;overflow:hidden;padding:0;white-space:pre}
#ue_highlight{font-variant-ligatures:none}
#ws-gutter{position:relative;padding:0;min-width:calc(6ch + 18px);clip-path:inset(0)}
.code_lines{position:absolute;top:0;left:0;white-space:pre}
.code_line{line-height:inherit;font-family:inherit}
#ws-gutter .code_lines{left:10px;right:8px}
#ue_highlight .c-cm,#lua-hl .c-cm{color:#8eaa8e}
#ue_highlight .c-st,#lua-hl .c-st{color:#d9ad82}
#ue_highlight .c-kw,#lua-hl .c-kw{color:#a7bcfb}
#ue_highlight .c-nm,#lua-hl .c-nm{color:#c3d5a5}
#ue_highlight .c-gl,#lua-hl .c-gl{color:#8dd3ca}
#ue_highlight .c-fn,#lua-hl .c-fn{color:#ded49e}
@media(forced-colors:active){
 #ue_highlight,#lua-hl{visibility:hidden}
 #ue_editor.code_painted,#lua-editor.code_painted{color:CanvasText}
 #ue_editor.code_painted::selection,#lua-editor.code_painted::selection{color:HighlightText;background:Highlight}
}
.ws-large-note{position:absolute;top:8px;right:8px;z-index:4;max-width:min(280px,calc(100% - 16px));padding:6px 8px;background:var(--bg3);border:1px solid var(--brd);color:var(--fg);font:12px/1.35 var(--mono);pointer-events:none}
.ws-large-note[hidden]{display:none!important}
#ui_preferences{background:var(--bg_inspector);width:min(100%,500px);border:1px solid black}
#ui_preferences label,#ui_preferences .sample{display:flex;align-items:center;justify-content:space-between;padding:8px;gap:6px;min-height:44px;border-bottom:1px solid #111}
#ui_preferences select{background:#111;color:white;border:1px solid #333;min-height:30px;padding:0 6px;width:55%}
#ui_preferences button{margin:8px}
#ui_preferences input{width:18px;height:18px;accent-color:#336647}
#ui_preferences .ue_title{cursor:default}
.k-field,.mn.k-field .d,.ue .field{color:var(--field)!important}
.k-property,.mn.k-property .d,.ue .prop{color:var(--prop)!important}
.k-method,.mn.k-method .d,.c-mt,.ue .method{color:var(--method)!important}
#scene-insp .comp-hdr{min-height:30px;height:auto;flex-wrap:wrap}
#scene-insp .comp-hdr>span{overflow-wrap:anywhere;white-space:normal}
#scene-insp .comp-hdr button{margin-left:4px}
#scene-insp .comp-body{overflow:visible}
#scene-insp .comp{flex-shrink:0}
#scene-insp .component_error{padding:8px;white-space:normal;color:var(--text_tree)}
#scene-insp .comp-hdr .ui_icon{color:var(--text_tree)}
#scene-insp .comp-hdr input[hidden]{display:none!important}
#callsMethodsList .call_stats{color:#ccc;white-space:normal;text-align:right}
#callsMethodsList .calls-m{height:auto;min-height:32px;flex-wrap:wrap}
#pnl-scene .hier>.ue_line{flex-wrap:wrap;height:auto;min-height:32px;row-gap:3px;padding-bottom:4px}
#pnl-scene .hier>.ue_line button{padding:0 4px}
@media(max-width:900px){#ui_preferences select,#ui_preferences button,#scene-insp .comp-hdr button{min-height:44px}#ui_preferences label{min-height:52px}}

#class_source,#class_source *{white-space:pre!important;font-family:Consolas,"Liberation Mono",monospace!important;line-height:1.65}
#class_source{margin:0;flex:none;width:max-content;padding:8px}
#class_source span{display:inline!important}
#rewind-class-view{min-width:0;flex:none}
#rewind-class-view .rewind-source-tools{display:flex;align-items:center;gap:8px;flex-wrap:wrap;margin:8px 0}
#rewind-class-view .rewind-source-code{font:13px/1.65 Consolas,"Liberation Mono",monospace;font-variant-ligatures:none;white-space:pre;overflow:auto;tab-size:4;padding:0;margin:0;max-height:70vh;background:var(--bg);overflow-anchor:none}
#rewind-class-view .rewind-source-surface{display:block;position:relative;overflow:hidden}
#rewind-class-view .rewind-source-row{display:block;position:absolute;white-space:pre;line-height:inherit;width:max-content}
#rewind-class-view .rewind-source-tools input{flex:1;min-width:120px;max-width:320px}
#rewind-class-view .rewind-source-code mark{color:inherit;background:#735824}
#rewind-class-view .rewind-source-code mark.rewind-current-hit{color:#111;background:#f2c65c;outline:1px solid #f2c65c}
#rewind-class-view .rewind-source-code a{font:inherit;color:var(--type);text-decoration:underline dotted;text-underline-offset:2px;cursor:pointer}
#rewind-class-view .rewind-source-code a:hover,#rewind-class-view .rewind-source-code a:focus-visible{color:var(--fg);text-decoration-style:solid}
#rewind-class-view .rewind-source-note{white-space:normal;overflow-wrap:anywhere;min-height:1em}
#pnl-code .rewind-source-structure{margin:8px 0;padding:4px}
#pnl-code .rewind-source-structure summary{cursor:pointer;color:var(--fg);padding:4px}
#pnl-code .rewind-source-structure[open]{overflow:auto}
#rewind-class-view .rewind-source-choices{display:flex;gap:5px;flex-wrap:wrap}
#rewind-class-view .rewind-source-choices .btn{max-width:100%;height:auto;white-space:normal;overflow-wrap:anywhere}

#pnl-code .mem-bar{flex:none;left:0;z-index:2}
#inspect_nav{display:none;align-items:center;gap:2px;background:#111;flex:none;height:34px;padding:3px}
.inspecting #inspect_nav{display:flex}
#inspect_nav button{height:26px;flex:1;background:#404040;color:white}
#inspect_nav button.active,#inspector_home.active{background:#336647}
body.other.browse #app-sidebar{visibility:visible!important;bottom:52px}
@media(min-width:861px){
body.other.inspecting #app-sidebar{display:flex!important;position:relative;inset:auto;visibility:visible;transform:none;width:clamp(245px,23vw,410px);height:calc(100% - 70px);margin-top:34px;resize:horizontal}
body.inspecting .main-area{flex:1;min-width:0;width:0!important}
.inspecting #ue_return button:last-child{display:none}
}
#pnl-calls .calls-row{display:grid;grid-template-columns:58px minmax(0,1fr) auto;overflow:hidden;align-items:center}
.call_content{overflow:auto;white-space:nowrap;scrollbar-width:none}
.call_content .cr-cb{margin-left:10px}
#calls-log .cr-f{cursor:pointer;color:#ff9c4a;font:inherit;font-weight:600;background:none;border:0;padding:0}
#calls-log .cr-f:hover,#calls-log .cr-f:focus-visible{text-decoration:underline}
#calls-log .cr-t{font-variant-numeric:tabular-nums}
#calls-detail pre{white-space:pre-wrap;overflow-wrap:anywhere;user-select:text;max-height:54vh;overflow:auto}
#calls-detail header{display:flex;justify-content:space-between;align-items:center;gap:12px}
#calls-detail strong{color:var(--mth)}
#calls-detail small{color:var(--fg-dim)}
.calls_search label{white-space:nowrap}
#calls-log .cr-c{color:#2df7b2}
#calls-log .cr-t{color:#aaa}
#calls-log .calls-row:nth-child(even){background:#191919}
#calls-log{min-height:145px}
.call-actions{display:flex;gap:3px;white-space:nowrap}
.call-actions .btn{font-size:12px;padding:3px 6px;min-height:24px;height:26px}
.call-editor{margin:auto;color:var(--fg);background:var(--bg3);border:1px solid var(--brd);width:min(560px,92vw);max-height:85vh;overflow:auto;padding:16px;overflow-wrap:anywhere}
.call-editor::backdrop{background:#0009}
.call-editor p{white-space:pre-wrap;margin:10px 0}
.call-editor .btn{margin:4px 6px 4px 0}
.call-editor label,.call-editor .inp,.call-editor textarea{display:block;width:100%;margin:7px 0}
.call-editor textarea{font:13px var(--mono);color:var(--fg);background:var(--bg);padding:8px}
@media(max-width:650px){#pnl-calls #calls-log .calls-row{grid-template-columns:44px minmax(0,1fr);grid-template-rows:20px 28px;padding:0 4px;gap:0}.call-actions{grid-column:1/3;justify-content:end}.call-actions .btn{font-size:11px;height:23px;min-height:0}}
#calls-status{min-width:200px}
#pnl-calls>div:not(#calls-log){flex-shrink:0}
.call_heading{display:flex;gap:12px;padding:5px 10px;background:#2b2b2b;color:#ccc}
#callsMethodsList .calls-m{opacity:1}
#callsMethodsList .calls-m>span:first-of-type{overflow-wrap:anywhere;white-space:normal;min-width:160px}
#pnl-calls .calls_toolbar{display:flex;flex-flow:row wrap;align-items:center;gap:6px 10px;padding:8px 12px;border-bottom:1px solid var(--brd);background:var(--bg2);font-variant-numeric:tabular-nums}
.calls_toolbar label{display:inline-flex;align-items:center;gap:5px;color:var(--fg-dim)}
.calls_toolbar input[type=number]{width:75px}
.calls_options{flex:none;max-height:34vh;overflow:auto;background:var(--bg);border-bottom:1px solid var(--brd)}
.calls_options summary,#rewind-sources summary{padding:7px 12px;cursor:pointer;color:var(--fg-dim)}
.calls_options summary:hover,#rewind-sources summary:hover{color:var(--fg);background:var(--bg3)}
.calls_toolbar .inp,.calls_toolbar .btn,#pnl-scanner .scan_controls>*{min-height:32px}
#calls-filter{flex:1;min-width:130px;max-width:420px}
#calls-status{flex:1;overflow:auto;font-size:12px;white-space:nowrap;min-width:120px;color:var(--fg-dim)}
.calls_options:not([open])~.calls_search .calls_detail{display:none}
#pnl-calls .call_heading{align-items:center;background:var(--bg3);padding:4px 12px}
#calls-log .calls-row:nth-child(even){background:rgba(255,255,255,.025)}
#calls-log .calls-row:hover{background:var(--bg3)}
#pnl-scanner .scan_controls{gap:6px;padding:0 0 10px}
#pnl-scanner #scan-value{flex:1;min-width:120px}
#scan-list .scan_row{display:grid;grid-template-columns:minmax(0,1fr) auto;gap:3px 14px;align-items:center;margin:0;padding:8px 12px;border:0;border-bottom:1px solid var(--brd);background:var(--bg);border-radius:0}
#scan-list .scan_row:hover,#scan-list .scan_row:focus-visible{background:var(--bg3)}
.scan_row strong{grid-row:1/3;grid-column:2;font-variant-numeric:tabular-nums;color:#89dbb6;max-width:32vw}
.scan_row .scan_meta{margin:0;grid-column:1;font-size:11px}
#scan-status,#scan-count{color:var(--fg-dim);font-size:12px;font-variant-numeric:tabular-nums}
#rewind-panel{padding:14px;background:var(--bg2)}
#rewind-panel p,#rewind-panel label,#rewind-panel .inp{margin:4px 0}
#rewind-panel label,#rewind-panel p{font-size:12px;color:var(--fg-dim)}
#rewind-panel #rewind-recovery-status{color:var(--fg);overflow-wrap:anywhere}
#rewind-panel #rewind-auto-description{display:flex;align-items:center;gap:4px;font-size:12px}
#rewind-panel [hidden]{display:none!important}
#rewind-panel #rewind-sources{margin-top:10px;border-top:1px solid var(--brd)}
#rewind-panel summary{padding-left:0}
#rewind-panel #rewind-progress{accent-color:#77cc9c;margin-top:8px}
#rewind-panel #rewind-pair-result{user-select:text}
#rewind-panel #rewind-start,#rewind-panel #rewind-cancel{min-height:30px}
#rewind-panel label:has(#rewind-reuse){display:inline-flex;width:auto;gap:4px}
#ue_scope label,.ue_member>span{display:flex;align-items:center}
#ue_scope label{gap:4px}
#ue_scope label .bnm-symbol{margin-right:0}
.ue_member>span .bnm-symbol,.mrow .bnm-symbol{flex:none}
.ue_member>span .member_name{overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
#ue_info .ue_line:has([data-icon]){flex-wrap:wrap;height:auto;min-height:32px}
#ue_info .ue_line:has([data-icon]) button{display:inline-flex;align-items:center}
#ue_info #ue_scope{height:auto;min-height:32px;gap:5px;flex-wrap:wrap}
#ue_info #ue_scope label:first-of-type{margin-left:4px}
#pnl-calls :focus-visible,#pnl-scanner :focus-visible,#rewind-panel :focus-visible{outline:2px solid #eea64f;outline-offset:-2px}
@media(max-width:740px){
 #pnl-calls>.calls_toolbar:first-child{flex-wrap:wrap!important;gap:5px;padding:6px;max-height:24vh;overflow:auto}
 #pnl-calls .calls_toolbar>*{margin:0;font-size:12px}
 .calls_toolbar input[type=number]{width:58px}
 #pnl-calls .calls_search{padding:6px;gap:4px}
 #pnl-calls #calls-status{flex-basis:100%}
 #pnl-scanner .scan_controls label,#pnl-scanner .scan_controls button{flex:1}
 #pnl-scanner .scan_controls select{width:100%}
 #rewind-panel{padding:10px}
}
.dn_namespace{background-image:url(data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAABAAAAAQCAYAAAAf8/9hAAAACXBIWXMAAA7DAAAOwwHHb6hkAAAArElEQVR4Xq2TsQ3DIBREM0JGyCgRW9DTMwtTUKZggCxB7xEoEFCSXAEyRxQS2ZZ+c/f0EPr4ctoXQrjmnB/vqW1at8/AgJ0EKaWnMaYKITAs6DkYsIOAIaUUC5CR/IvAez8ByFjA9x+AVY9sON1a+6sA7MjsS611jTFufAVk6Bp3vsA597mcDwFLDAELwXILWGOHSil3dH+tUUrJAmQkWD7lLrgtnvKhn+n4vABvBp7lZjvuiQAAAABJRU5ErkJggg==)!important}
.dn_struct{background-image:url(data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAABAAAAAQCAYAAAAf8/9hAAAACXBIWXMAAA7DAAAOwwHHb6hkAAAAOklEQVR4Xt2QMQoAMAgD/aPf851ZWzp2UdRBSSBLlBtO5gPgVPoBRC3TZYC+g+ihJPFtzp0F0JfIkwuvxKJS+ciC7wAAAABJRU5ErkJggg==)!important}
.dn_enum{background-image:url(data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAABAAAAAQCAYAAAAf8/9hAAAACXBIWXMAAA7DAAAOwwHHb6hkAAAAcElEQVR4Xt2SsQ2FMAxEmYMpWIwR2IaKMehYgAUYwP+Lk9vA0QUhnSU3iEiv8SUnn53mfQdA5+52Um4YNWnAi+vUl3loK1ijFjG4HvzsX8EatajBI9TCmbFDdaAzb8soZiAz6y3ozPmp5/ee/3kf5wAMkEMzv2Vm2AAAAABJRU5ErkJggg==)!important}
.dn_interface{background-image:url(data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAABAAAAAQCAYAAAAf8/9hAAAACXBIWXMAAA7DAAAOwwHHb6hkAAAAkElEQVR4Xu1SIQ6EMBDsT+6ewh/4wLkz/ADDOwiWIPsIFBaD5uyJgmgrC9OEzQICsRI2mXQ7O7PdtFU3CO/92zmnVwQGDZ6LEmttASA/mE1WtkGlFQF78KhD9Bl+/5DXXQRycGiAk3bmcxMNkXl9GyogZ6MS3/ZjmMyMlbhY30QXgJnAG4gnEN+B/BXk/+CJBc8mVhfGFRsSAAAAAElFTkSuQmCC)!important}
.dn_event{background-image:url(data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAABAAAAAQCAYAAAAf8/9hAAAACXBIWXMAAA7DAAAOwwHHb6hkAAAAhElEQVR4XtWRsQmAMBREM4K1U1i5leACggO4g42VY9hlARdwgN8kaWM+iFE/hkunB1eFdy/w1XdCRIVzjkL9s5DAWttvevJLV55d54YHCLbroRawMabKtEsYt0f4VhaAdtnwxgPt68BhT8GjSuXyVQYAGLiCgMErCDjXLmDYHs/F8N+yA5fjDEynEM+tAAAAAElFTkSuQmCC)!important}
.dn_icon{display:none}.show_icons .dn_icon{display:inline-block;width:16px;height:16px;flex:none;vertical-align:-3px;margin-right:5px;background-position:center;background-size:16px 16px;background-repeat:no-repeat;pointer-events:none}
.dn_assembly{background-image:url(data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAABAAAAAQCAYAAAAf8/9hAAAACXBIWXMAAA7DAAAOwwHHb6hkAAAAS0lEQVR4Xs2SsQ0AIAgEmY39d1EbWu2+MBrhJcZPLnR3DbKamXUvW4GqnoCAKUPAlnHZMm6k/EhQS5v5UwBogWAxAbh+3XyBF8neAJVVQOLD61qtAAAAAElFTkSuQmCC)!important}
.dn_component{background-image:url(data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAABAAAAAQCAYAAAAf8/9hAAAACXBIWXMAAA7DAAAOwwHHb6hkAAAAhklEQVR4XrWTwQ2AIBAEqcMqLMkGLMGGLMMibMMPgadmH5coOeZMjJdsgMcOYY9LbeWcx1LKIWmfuHzzvs6nBBA2b8sgASQ2dyFapZ4ZAW4+L8wPtfkAgGUQCk/S2W52Adi+BsDd8QIygPP+s9Y6ue008w3AIUIZAEMMARKF+PmL/z1k8ZhfVF3/7pBb/jcAAAAASUVORK5CYII=)!important}
.dn_clear{background-image:url(data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAABAAAAAQCAYAAAAf8/9hAAAACXBIWXMAAA7DAAAOwwHHb6hkAAAA8klEQVR4XtWSPQrCQBSEvYA3sLawEqzsQhorDxAri72BHkA9gI21iI1YaCGooASCEixU0EqQBMFCRSxEyE/5ZBa2CJqFmMrAsOyDGb6dlwQ+3/eV1/1G56VOnudFEg9wXbe2bTaom07SosoCBlOf89nlZJOmaaSqqhAPEATl625NvVyKh6zqFW7ez8Y0UDK0abeIMQbT9wAIl4d9pFExL0J44KHfCcP/DIDQhSCZlgoys5QA6DjD8KFAiYY1GQI5UCTwMbNMQ94BsGH8tgWUCyqcYR0A/wkjVvnTf+A4ThYXgSmRdI0YxguIqNgBkif8VQdvDTK14btKFbwAAAAASUVORK5CYII=)!important}
.dn_copy{background-image:url(data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAABAAAAAQCAYAAAAf8/9hAAAACXBIWXMAAA7EAAAOxAGVKw4bAAAAdElEQVR4XsXQsQqAMAwE0Itkab+ti/qd6pJvK6hDBAcVo8WSwbe005E7UlUQEa5yzooPQgjEeJFSQomI7C+jYBwmPOn69vg3cOKzsz3xbplXG1DX2eKqzpZ/g/8DGCV2C1+AiPgCYoyEC1WFfwPTsRKbfpU2HT8lXBi8cSwAAAAASUVORK5CYII=)!important}
.dn_hidden{background-image:url(data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAABAAAAAQCAYAAAAf8/9hAAABqklEQVR4Xo1TP0gCYRR/OhqBSwoVoUO1NER/hmhJlwi8SBuCa2nQxnBoNKkGlzDvmtqkJWqwKK0p1FobdKhACruW6ojwJHBx+Lr38PTozqMPHr/3/X7v/e7jfd8BrkajkVKDtWKtxS2pUdPx29BtYcHx5CC74GaY8vmOTam6/EH756sMNqexzsrg9XYzzI5Gehni290NGT6dpLG5YNVraxmMq1C4j284pctTEjyLKzC9e4CpoobP4XCUzQzsulzp6R9qC31Ts1rqRHP8iKmB7uuex8M9GPAtwPDqOqh7UCoPVCQIQlcTOwrFcJCO7hwdU48twvfEHB2/GA5B86cO1Wq1u4lK4PBo4jj5RCLBOI5jkiTRDVzz85gjRxpdrd4Er+jrpYICFfj9fpbNZhnyei2fz6NmNEFR10yocX8eEhNF0VBjwyQQCIDZcrvdhLIsm+q5XI6GqGiFyeQ+nGXOEbVGDIOmM1fQYCcajRLp9Xjb6HK5gOd5iEQimOs0QuKxV5sDTblUKjOlVkekPfJWmv4lCrFYDOLxLQgtBwlxj7ylpi3jL02R+o/2C+6+n1G51GsnAAAAAElFTkSuQmCC)!important}
.dn_field{background-image:url(data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAABAAAAAQCAYAAAAf8/9hAAAACXBIWXMAAA7DAAAOwwHHb6hkAAAAiklEQVR4Xt2QvQmFMBRGHcENfDvZuYBrvAkcQARLZxCcQiytba8WNynz+Io88meIXTBw4HKTc4oU+R0p5YeZRyGEApixeyT286aqdgKYrVCS2HSLWvcDYLZCXiAknnSBf6CoB3Ab0A90wBUTAz75BMxPpFCA9CfGRGb+ElHpBbDEpRFKEqMhV3w5PwVEQ/fo0vvtAAAAAElFTkSuQmCC)!important}
.dn_external{background-image:url(data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAABAAAAAQCAYAAAAf8/9hAAAACXBIWXMAAA7EAAAOxAGVKw4bAAAAsUlEQVR4Xt1TQQoDIQyMxZPPEo8+ovsDX+HZH3Qf4dF3eU0dyaGyhh5aKHRgYIi7k5hEw8z0CW6DvzWwEMYYAnrvjyHuisHpnDteA8y8ViAfnNClFIoxglPDGAmUK1xNUkoUQiCgtaaaWCl9OwqYiMGkxGAiiWAgQKlvcDEZOL43xlrrluiDABrZ14nsNhGNGuScM3vvwakRw5k2xmUX0HXcWc0ssLufpVGgvkiCP3hMT/2+erVJMsnOAAAAAElFTkSuQmCC)!important}
.dn_code{background-image:url(data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAABAAAAAQCAYAAAAf8/9hAAAACXBIWXMAAA7DAAAOwwHHb6hkAAAAbElEQVR4XrXRwQmAQAwEwNS2Lfi1nny1AMFO7OruG2PAPJQgJrqw3CsDy1Frbe29S7akcWScN6FhOV4DmFkAhDXgKsZIDNjBvY5ErQOkyU5w4ESm1H5N6RspSgVxAMBTvwfqE94cZLb/A5Qn7D20Z1DAjlimAAAAAElFTkSuQmCC)!important}
.dn_scene{background-image:url(data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAABAAAAAQCAYAAAAf8/9hAAAACXBIWXMAAA7EAAAOxAGVKw4bAAABJElEQVR4XqWTvYqFMBCFJ3JR4itsu/gC1jbWFnLfYm0tbHwB0VZ3C4vb2gsi+Ci73YKFnaCWWSfIkA3p/ODAMZz8TUYmhIA7PI7jMK3AOOfAGKMgbmTKWmiiKCJdCAzv+w46etaCi77vpZC6ruH1eqGlRfQccQZEGIYYFNu2/ZZlid9SbdviuCo4s//mWKDQNM3bMAzSu64Lvu9LP88zTNOEVuDuKg8wYNs27gJpmoKK4zgQBIHQi0gkSfLzfD4hz3NAuq6TR0Y8z8PJaNkpYw1Q+P2tjq3rKsZxlP66v7EGBOf8XX2yOI6hKAr0WH1THxDG55LH1jEXkRpIvedHlmXNsixQVRVlTCeg7tL4PJVck7/0HBXRIOp/9CRD9vbfaMFN/gD5i/6KJpIaZQAAAABJRU5ErkJggg==)!important}
.dn_database{background-image:url(data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAABAAAAAQCAYAAAAf8/9hAAAACXBIWXMAAA7DAAAOwwHHb6hkAAAATUlEQVR4XsWTQQoAIAgEe5v//0t12WtRUJcisxUS5uBlFlGDWwEoFrYCEWl0gdYvyUbBZCQ/4S9IMd9wFGip7gJ+hP9boA+JPGX+mXgqTLU4/zkl7TYAAAAASUVORK5CYII=)!important}
.dn_method{background-image:url(data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAABAAAAAQCAYAAAAf8/9hAAAACXBIWXMAAA7DAAAOwwHHb6hkAAAAxklEQVR4Xs2SrcoCQRiFvRRvwHuw6GXYbOa1WgSTiE3QZhAsBsEki1FEbCumDSIi8vGtYWbjkScMGFZmwLIDL4dz3uGZ30q5Rp7nVWNMbK0Vig8GGGN6f49M8/5W7doIFZ7ct2rdWnvabxJ1mzNNorXS8w3Fi5w+8woBbHfcWSlqTHWML8r+X67w5PSB6CuALQ9aiyIAOX0/4H59ajncfR4BTx4GcKsmhxSPuiwY4KrQAwi9RACeS/Q8IwD/M/7+kcK/crnrDc/jZxA4IG5tAAAAAElFTkSuQmCC)!important}
.dn_prop{background-image:url(data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAABAAAAAQCAYAAAAf8/9hAAAAAXNSR0IArs4c6QAAAARnQU1BAACxjwv8YQUAAAAJcEhZcwAADsMAAA7DAcdvqGQAAAAYdEVYdFNvZnR3YXJlAHBhaW50Lm5ldCA0LjAuMvvhp8YAAACtSURBVDhPpZDBDcQgDARTG38K4E8tVEGdfH23ltbZEBA6HdJExHjWJJeZ/cW9WSzUxxg2Ef3bANYglFIspeS01h4h7sVGRIBGiqDWGrKGhKABaNDJs9x793f3KM0BOl2u7nvUfgpgCGVwDMg5PwIUfN4rgOBAJ61AzxfvP8p6E538CljJeEd9gv13AA52Ms4JJMJ/dpRVIlwRsJMZsFsRwBusrn3CH5CIHp6x6wMQ8ZH6L0gAuQAAAABJRU5ErkJggg==)!important}
.dn_refresh{background-image:url(data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAABAAAAAQCAYAAAAf8/9hAAABs0lEQVR4Xo1SPUhCURS+NDS8xTfVUiBtDoLg4mIoBNHgUA0tCro36NDSC3TIhpZslcAMCVp6RIM4VJKLiwkZCA2ZUpPBM8g3tLzOd3lHVLI88Hnv+Xmf3zn3CMuyxCQzTdOyEZ9UMyP+MVfiSjy2jSMiyU1FQIVOAj6ow29/9MXqwY24rr1FESOoEwkoGf00v1tpvRH37RU9SuRcxikmtjL3guIeckHiGSHgj0lqzqcVRfqyAdnj4qACh5MwSgBG+pccpEIyLOxfEtqGW97Zr+6v9egaVBTllOPyFTCgcObWEpsnEheVZ0z+jiD9Q70OX0pntYTUMIHhiJzJ4u1sBcU6P2Op9spkPFyj2ny3cHILGJJKELCQdxHHMSv0u+YyJDmI3qm9OD2rSgNGSp1mD2KEBDudbp9nxINXJYFDmeUYFXzhCOAHwyJwKoAcm53vsYJyyLsgLzuFB7SUxJAIqo0UYsjB7NrycAt5bd09WBrsQqHykiTXAHBHjOdk1+b5FbgfPVt6wkv8CdSg9rdVjtGylEu7K2LZNS/GDTHkUIPakUViG1qSVrPTxQ5I4I4YcuPEP2RdUETvmgYdAAAAAElFTkSuQmCC)!important}
.dn_gamepad{background-image:url(data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAABAAAAAQCAYAAAAf8/9hAAAACXBIWXMAAA7DAAAOwwHHb6hkAAAAm0lEQVR4XrWTPQqDYBBEPUKOYpHCMoWHsEiRiwRrtcoFzAlCilTiHRIQa4s0Eghs8/2Um1SL3TCCC9M+5u2yyXJCCC/nXJrwYwD9R2KMp9WAY1vo9JnUe38VkR0NyOq95peD9mOnpkQCLE1XmRIJsAAlDABKGACUSED5OBuAVrg/b6ZAL3F4D/QSrfL8nakzgsoYACpv/0z8O/8Au3wolvjnFWsAAAAASUVORK5CYII=)!important}
.dn_ctrl{background-image:url(data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAABAAAAAQCAYAAAAf8/9hAAAACXBIWXMAAA7EAAAOxAGVKw4bAAABvElEQVR4Xn2SUWRbURzGv3PXhzUpeUj61o5NiFIdYda+RUQfkoxtfboaYdYR8pgoeR43QrLXMbaQsFn7Fpqnuglh9M6ElslleQl9q9tmLJox2beySG/P6Y+fv3v4/v9zzzkCCkajkZdll76gy5TAofv0tcfjOQURivASy2Gv1wvl83nMkslkEI/HHU3T4mxyJCThOZYvnU7nUalUQtEoIhgMggGcn19g59VLEDQajTOurcoa6I7jfEyn06jX6vB6F+Dm+dazq50kk8k3Gm6y1Wq1oOu6NEzw4X0VzWYT5Kmswf1qtYq1tYdQ4fP5MBgMMJlMHsga/KYYj8dQwSAIhBCXsgb9QqHALR5ARb//A+FwGOSb5jrAbRbd7/fDsixYXy3JFf+CUTSuzoi8E65wzbZtLZfLTQPr6xtIJhK4Oz+Pk+Nj7O3vIZvNIhKJNAE8EbeFy+UyeKUwDAMEqVQKsVgMgUDgE4AdPqSRUIUrlQpCodBPAG/pCr1DbfqZQWv2v/90u91JNBqd+u+b60P6GIRrU93M0e/D4XBVMnmTL+0IxDRNKOGURXrSbrevTXZNUyL+N2Ex6T35ZDV/Ad740yicKKkNAAAAAElFTkSuQmCC)!important}
.dn_highlight,.dn_mouse{background-image:url(data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAABAAAAAQCAYAAAAf8/9hAAAACXBIWXMAAA7DAAAOwwHHb6hkAAAA4klEQVR4Xq2Ruw2DQBBEKcGluASLnALIHJDTgiNSN4DkIsjJiZyQuwCCC45PeOYFgzCytSD5pNFq4eYxu0TrMwzDA43jGCQ9i6wjY9M0gRrHcVAvkAnAjLGu65DnOZUeiA1QZExd1wV6Kr3emQBi82UMWZYBoF/GOZQAE5C2bZcEh3ZARUmSCHJ3zp0O/YW1qqoC8jQhSICtyrIM3vtX3/fnPQv9qqIoSOKmabqYAC6naaq9YPzQDLn+BGCmMjsAQPTagTmCYlKVAti8o9segNOiMGxSODOFzIjLmNazK8Vf9AaVl568s+QD7wAAAABJRU5ErkJggg==)!important}
.dn_preview{background-image:url(data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAABAAAAAQCAYAAAAf8/9hAAAACXBIWXMAAA7DAAAOwwHHb6hkAAAAyElEQVR4Xs2ROw7DIBBEOULO5N693XMWt4geKaVv4Z7KOQI3ICmgJXrNaqPYzkeKFKQRuzuehwXmZ6uUcq61NkT9dfhTiISnaZIwtUDeDVtrBUCtIS/Dfd+3lJIAqJlpyG6467q2LAtBLWZ4zxAaHfbe028KT0MQAIabGscR7fkCkI/W9dKu+cauA1seGQG4GCNDwqJhGFoIoc3zTK09fU/O5JxPkLhlfQo98yOPrLwCf4EBnZ2eE3a8x6eExMdQlRzzI8/8xboD/e3xb/xjZ3YAAAAASUVORK5CYII=)!important}
#pnl-native{min-width:0;overflow:hidden}
.native_layout{display:flex;flex-direction:column;min-height:0;flex:1}
#pnl-native [hidden]{display:none!important}
#native_rows{flex:1;overscroll-behavior:contain}
#native_rows table{width:100%;border-collapse:collapse;font-variant-numeric:tabular-nums}
#native_rows th,#native_rows td{padding:2px 7px;border-right:1px solid var(--brd)}
#native_rows th{position:sticky;top:0;background:var(--bg3);z-index:1;font-weight:500;color:var(--mth)}
#native_rows td .btn{font:inherit;background:transparent;border:0;padding:1px 2px}
#native_rows tr:nth-child(even){background:#8881}
#native_rows tbody tr:hover{background:#739ac521}
#native_rows tr.native_selected{background:#df96352b;box-shadow:inset 3px 0 var(--mth)}
#native_rows .native_jump{background:#5fc5c321;color:#86e2dd}
#native_rows .native_call{background:#c59aff22;color:#e3c1ff}
#native_status{white-space:nowrap;overflow:auto;color:var(--mth);font:12px monospace}
.native_bar{display:flex;gap:4px;padding:5px;align-items:center;overflow:auto;flex:none;border-bottom:1px solid var(--brd)}
.native_bar>*{flex:none;white-space:nowrap}
.native_bar .inp{flex:1;min-width:105px}
#native_context{padding:9px;border-top:1px solid var(--brd);background:var(--bg2);overflow:auto;overflow-wrap:anywhere;max-height:42%;overscroll-behavior:contain}
#native_context .inp{max-width:320px;vertical-align:middle}
#native_context .btn,.native_bar .btn{margin:2px}
#native_result button{white-space:normal;text-align:left;overflow-wrap:anywhere}
#native_menu{position:fixed;inset:auto;margin:0;padding:6px;border:1px solid var(--brd);background:var(--bg2);color:inherit;max-height:85dvh;overflow:auto;box-shadow:0 6px 26px #0008}
#native_menu[open]{display:grid;gap:3px}
#native_menu button{text-align:left}
#native_menu::backdrop{background:#0002}
.native_snippet{display:block;white-space:pre;overflow:auto;color:#94d8d1;background:#0003;padding:6px}
@media(pointer:coarse),(max-width:680px){
#pnl-native .btn,#pnl-native .inp,#native_rows td .btn{min-height:42px}
#native_rows td{padding:1px 4px}
#native_rows:not(.native_dump) tr>*:is(:nth-child(3),:nth-child(4)){display:none}
#native_rows td:first-child{position:sticky;left:0;background:var(--bg2)}
#native_context{max-height:48%}
#native_menu{width:min(94vw,380px)}
}
@media(max-height:500px){#native_status{padding:2px!important}.native_bar{padding:1px}#native_context{max-height:55%}}
#pnl-native .native_layout{display:grid;grid-template-columns:minmax(0,1fr);grid-template-rows:minmax(0,1fr);position:relative}
#native_layout:has(#native_context:not([hidden])){grid-template-columns:minmax(0,1fr) var(--dock,34%)}
#native_layout #native_context{max-height:none;min-height:0;border-left:1px solid var(--brd);border-top:0;padding:12px;background:var(--bg)}
#native_split{position:absolute;z-index:3;top:0;right:var(--dock,34%);transform:translateX(50%);width:74px;height:12px;accent-color:#e48a38;cursor:ew-resize}
#native_heading{display:block;color:#ffad5c;font-size:15px;margin:6px 0}
#native_name{font:12px/1.6 monospace;color:var(--fg-dim);margin:8px 0 15px}
#native_context h4{padding:7px;background:var(--bg3);margin:12px 0 6px}
#native_context pre{white-space:pre-wrap;line-height:1.55;color:#8fd7cd}
#native_context .inp{display:block;margin:7px 0;max-width:100%;width:100%;padding:7px}
#native_context textarea{height:clamp(120px,24vh,280px);resize:vertical;font:14px/1.5 monospace}
#native_context .btn{min-height:31px}
#native_status{background:var(--bg2);color:var(--fg);border-bottom:1px solid var(--brd)}
#native_rows .btn{white-space:nowrap}
#native_rows th{color:#ddd;text-transform:uppercase;font:11px/2 system-ui;letter-spacing:.04em}
#native_rows td:nth-child(4){color:#aaa!important}
#native_rows td:nth-child(5){min-width:195px}
#native_rows tr.native_selected{background:#355445;box-shadow:inset 3px 0 #7acc99}
#native_rows tbody tr{cursor:pointer;height:24px}
#native_rows .method_batch button{display:flex;align-items:center;width:100%;gap:16px;background:none;border:0;border-bottom:1px solid var(--brd);height:34px;text-align:left;font:inherit}
#native_rows .method_batch button span{color:#7ed4c1}
#native_rows .method_batch button:hover{background:var(--bg3)}
.ue_member,.loop-row,.runtime_info_row,.scan_row{content-visibility:auto;contain-intrinsic-size:auto 40px}
#native_rows .method_batch button{height:var(--method-height)!important;min-height:var(--method-height)!important;max-height:none!important;margin:0;box-sizing:border-box}
#native_rows .method_batch{overflow-anchor:none}
.native_empty{padding:24px;color:var(--fg-dim)}
.native_empty strong{font-size:17px;color:var(--fg)}
.more_rows{display:block;width:100%;padding:8px}
#pnl-native [hidden],#native_rows .method_batch [hidden]{display:none!important}
#ue_info{padding:0 6px 6px;border-bottom:1px solid #444}
#ue_info .ue_line,#ue_info #ue_scope{padding:3px 0!important;height:auto;gap:4px;align-items:center}
#ue_info .ue_line>*{margin:0!important;min-width:0}
#ue_info #ue_scope button{width:auto;min-width:0;padding:4px 10px}
#ue_info #ue_scope label{padding:4px}
#ue_info #ue_filter,#ue_info #ue_name{flex:1;min-width:80px;width:0}
#ue_info #ue_filter+.tint{width:auto;flex:none}
.ue_identity summary{cursor:pointer;color:var(--fg-dim);padding:5px 0}
.ue.insp{container-type:inline-size}
#ue_members{padding:0;overflow:auto;scrollbar-gutter:stable}
#ue_members .ue_member{grid-template-columns:minmax(0,1fr) minmax(0,1fr);gap:6px;padding:7px 9px;min-height:42px}
#ue_members .ue_member:has(.ue_eval){grid-template-columns:minmax(0,1fr) auto}
#ue_members .ue_member>span{align-items:flex-start;white-space:normal;overflow-wrap:anywhere;gap:5px}
#ue_members .member_name{white-space:normal;overflow-wrap:anywhere;min-width:0;line-height:1.4}
#ue_members .member_name small{display:block;font-size:11px;color:#aaa}
#ue_members .ue_eval{flex-direction:row;align-items:center;gap:4px;min-height:0;flex-wrap:wrap;justify-content:flex-end}
#ue_members .ue_eval button{min-width:0;margin:0;padding:4px 8px;height:auto}
#ue_members .ue_args,#ue_members .ue_result{grid-column:1/-1;background:#141414;border-left:2px solid #4e9673;padding:10px;display:grid;gap:8px;color:#d9e7df}
#ue_members .ue_result{white-space:pre-wrap;overflow-wrap:anywhere}
#ue_members .ue_result[data-error=true]{border-color:#dc7560;color:#ff998b}
#ue_members .ue_args label{display:grid;grid-template-columns:minmax(92px,35%) 1fr;gap:8px;align-items:center;white-space:normal;overflow-wrap:anywhere}
#ue_members .ue_args small{display:block;color:#aaa}
#ue_members .ue_args input,#ue_members .ue_args select{width:100%;min-width:0;height:32px;margin:0}
#ue_members fieldset{margin:0;border:0;padding:0;display:flex;gap:6px;justify-content:flex-end}
#ue_members .ue_member:hover{background:#282828}
#pnl-calls .calls_toolbar,#pnl-scanner .scan_controls{gap:6px;padding:7px;background:var(--bg)}
#calls-filter{flex:1;min-width:140px}
#calls-unwatch,#calls-scene-btn{font-weight:600}
#pnl-calls .calls_options summary{color:var(--fg-dim);padding:7px 10px}
#pnl-calls #calls-status{margin-left:auto}
@media(min-width:901px) and (max-width:1500px){
 #pnl-scene .scene-mgr{grid-template-columns:minmax(290px,32%) minmax(0,1fr);grid-template-rows:minmax(0,2fr) minmax(0,1fr)}
 #pnl-scene .scene-mgr .insp{grid-column:2;grid-row:1}
 #pnl-scene .scene-mgr>.ue_console{grid-column:2;grid-row:2}
}
@container(max-width:480px){
 #ue_members .ue_member:has(.ue_eval),#ue_members .ue_member{grid-template-columns:minmax(0,1fr)}
 #ue_members .ue_eval{justify-content:flex-start}
}
@media(max-width:900px){
 #native_layout:has(#native_context:not([hidden])){grid-template-columns:minmax(0,1fr)}
 #native_layout:has(#native_context:not([hidden])) #native_rows,#native_layout #native_split{display:none}
 #native_layout #native_context{border:0}
 #native_layout #native_context .btn,#ue_members button,#ue_members .ue_args input,#ue_members .ue_args select{min-height:42px}
 .ue #ue_info{max-height:39%}
 #ue_info #ue_scope{flex-wrap:nowrap;overflow-x:auto}
 #ue_info #ue_scope>*{flex:none}
 #native_rows tbody tr{height:44px}
}
#pnl-scene .scene-mgr.expanded{grid-template-columns:100%;grid-template-rows:100%}
#pnl-scene .scene-mgr.expanded>.ue:not(.insp){display:none!important}
#pnl-scene .scene-mgr.expanded .insp{grid-area:1/1}
#class_source span.native_snippet{display:block!important}
@media(max-width:900px){.ue_expand{display:none}}
#native_context details{border-bottom:1px solid var(--brd);padding:4px 0}
#native_context summary{padding:7px;cursor:pointer}
#native_watch{color:#74cc9f;font:13px/1.6 monospace}
#native_regs,#native_frames{padding:5px 8px;min-height:60px}
#native_context h4{font-weight:500;letter-spacing:.03em}
#native_layout #native_split{top:50%;width:6px;height:68px;appearance:none;background:#555;border-radius:4px;transform:translate(50%,-50%);margin:0;touch-action:none}
#native_split::-webkit-slider-thumb{appearance:none;width:6px;height:68px;background:#888;border-radius:4px}
#native_split:is(:focus,:hover)::-webkit-slider-thumb{background:#ff9942}
#pnl-native .native_tabs .btn{border:0;background:transparent;color:var(--fg);padding-inline:10px}
#pnl-native .native_tabs .btn:hover{background:var(--bg3)}
#pnl-native .native_tabs button[aria-pressed=true]{box-shadow:inset 0 -2px #e8883d;background:var(--bg2)}
#native_result button,#native_context .btn,.native_tabs button,#ue_members .ue_args input,#ue_members .ue_args select,#ue_members button{max-height:none}
#native_result button{height:auto;min-height:32px}
#native_rows tbody tr{scroll-margin-top:36px}
#ue_members .ue_args input,#ue_members .ue_args select{border:1px solid #494949;padding:4px 7px}
#ue_members .ue_args :focus-visible{outline:2px solid #6bbe94}
#ue_members .ue_args{background:#1b2220}
#ue_info #ue_scope{row-gap:5px}
@media(max-width:900px){
 #native_rows td:nth-child(5){min-width:120px}
 #native_layout #native_context{padding:8px}
 #pnl-native .native_tabs .btn{padding-inline:7px}
 #ue_info .ue_line:has([data-icon="highlight"]){flex-wrap:nowrap}
 #ue_info .ue_line:has([data-icon="highlight"]) button{flex:1;padding-inline:5px}
 #ue_info .ue_line:has([data-icon="highlight"]) .bnm-symbol{display:none}
}
:root{--dock_height:44px;--bar_height:42px;--control:30px;--edge:#393939;--muted:#b7b7b7;--focus:#81d1a7}
body .main-area,body.other .main-area{padding:var(--bar_height) 0 var(--dock_height)!important}
body .main-area>.tabs{height:var(--dock_height);padding:4px;gap:3px;scroll-padding-left:92px;scrollbar-width:thin}
.main-area>.tabs .tab,.main-area>.tabs #ue_windows_dock{height:calc(var(--dock_height) - 9px);max-height:none;min-height:0;border:0;background:#242424;color:#d7d7d7;flex:1 0 auto;padding:0 12px}
.main-area>.tabs .tab.active,.main-area>.tabs #inspector_home.active{background:#284e3d;color:#fff;box-shadow:inset 0 2px var(--focus)}
#ue_windows_dock{position:sticky;left:0;z-index:4;box-shadow:4px 0 #111}
body #ue_return{display:flex;height:var(--bar_height);padding:4px 9px;gap:7px;border-bottom:1px solid var(--edge);background:#131313}
#ue_return #view_title{font-size:15px;flex:1;overflow:hidden;text-overflow:ellipsis;white-space:nowrap;color:#f7f7f7}
#ue_return button,.view_box button,.modal-box .btn,.call-editor .btn,.ws-bar .btn,#pnl-info .btn,#pnl-mgr .btn,#pnl-settings .btn,#pnl-loops .btn,#pnl-ftrack .btn,#pnl-ctrl .btn,#pnl-inst .btn,#pnl-code .mem-bar .btn,.signal-hud .btn,.signal-hud .inp,#pnl-lua .ws-ibtn,.ws-out-hdr .btn,#app-sidebar .btn,.native_bar .btn,#inspect_nav button{max-height:none;min-height:var(--control);height:auto;padding:4px 10px}
#ue_return #ue_windows{background:transparent;color:var(--muted);border-right:1px solid var(--edge)}
#ue_return #ue_windows:after{content:"  Ctrl K";font-size:11px;color:#979797;margin-left:10px}
#ue_return button:hover,.main-area .tabs button:hover,#ue_menu button:hover{background:#434343;color:white}
body.other.inspecting #app-sidebar{margin-top:var(--bar_height);height:calc(100% - var(--bar_height) - var(--dock_height))}
body.other.browse #app-sidebar{top:var(--bar_height);bottom:var(--dock_height);margin:0;height:auto}
body :is(button,input,textarea,select,summary,[tabindex]):focus-visible{outline:2px solid var(--focus);outline-offset:-2px}
#inspect_nav{height:auto;min-height:calc(var(--control) + 8px);gap:3px}
#inspect_nav button{background:#292929}
#inspect_nav button.active{background:#274e3c;box-shadow:inset 0 -2px var(--focus)}
.view_box,#ue_menu.view_box{color:var(--fg);background:#202020;border:1px solid #525252;max-height:88dvh;max-width:96vw;padding:16px;margin:auto;width:min(560px,94vw);overflow:auto;box-shadow:0 16px 70px #0009}
.view_box::backdrop,.call-editor::backdrop{background:#0009}
.view_box h2{font-size:18px;margin:0;flex:1}
.view_box .view_top{position:sticky;top:0;padding:10px;display:flex;align-items:center;gap:8px;z-index:1;background:#202020;border-bottom:1px solid var(--edge)}
.view_box .inp{min-height:40px;padding:8px;flex:1;width:100%;min-width:0}
#ue_menu.view_box{width:min(810px,94vw);padding:0}
#ue_menu.view_box button{width:auto;min-height:36px;height:auto;max-height:none;margin:0}
#view_list{display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:12px;padding:12px}
#view_list h3{margin:0 0 3px;padding:6px;color:#7acb9f;font-size:13px;font-weight:600}
#ue_menu #view_list button{display:flex;align-items:center;gap:7px;white-space:normal;width:100%;min-height:50px;border-bottom:1px solid #333;background:#242424}
#ue_menu #view_list button:hover,#ue_menu #view_list button[aria-current=page]{background:#2d4b3b}
#view_list small{display:block;color:#bfbfbf;font-size:12px;line-height:1.35}
.view_tools{display:flex;gap:5px;flex-wrap:wrap;border-top:1px solid var(--edge);padding:12px}
#view_help section{padding:16px 0;font:15px/1.6 var(--ui)}
#view_help .view_top{padding:0 0 10px}
#view_help a{color:var(--focus)}
.view_tip{color:#d7d7d7;border-left:2px solid #d7914f;padding-left:12px;margin-bottom:0}
#value_box label{display:block;margin:14px 0 6px}
#value_box form>div{display:flex;gap:8px;justify-content:end;margin-top:12px}
#app_notice{position:fixed;right:10px;bottom:calc(var(--dock_height) + 10px);background:#2f2922;border:1px solid #a36931;max-width:min(500px,92vw);padding:12px;z-index:10001;overflow-wrap:anywhere}
#app_notice:not([hidden]){display:flex;gap:12px;align-items:center}
.modal-box,.call-editor{max-width:96vw!important;max-height:90dvh!important;overflow:auto;overscroll-behavior:contain}
.modal-box .modal-hdr{min-height:44px;position:sticky;top:0;z-index:2;background:#242424;padding:8px 12px;gap:8px;flex-wrap:wrap}
.modal-box .inp,.call-editor .inp,#app-sidebar .inp,#pnl-ctrl .inp,#pnl-inst .inp,#pnl-mgr .inp,#pnl-ftrack .inp,#pnl-info .inp,#pnl-loops .inp,.ws-actions .inp{min-height:var(--control);height:auto;max-height:none;padding:6px 9px;min-width:0}
.view_empty{margin:clamp(12px,4vw,60px) auto;padding:20px;max-width:480px;white-space:normal;color:var(--muted);font:14px/1.55 var(--ui);text-align:left}
.view_empty strong,#ctrl-insp>div>strong,.signal-empty strong{font:600 17px/1.4 var(--ui);color:var(--fg)}
.view_empty button,.native_empty .btn{min-height:var(--control);max-height:none}
#pnl-code .mem-bar{align-items:center;gap:6px;flex-wrap:wrap;padding:6px}
#pnl-code .view_empty .mobile-only{display:inline-flex!important}
#inst-list>div:first-child{position:sticky;top:0;background:var(--bg);z-index:1;padding:5px 0}
#inst-list .table{width:100%;table-layout:fixed}
#inst-list td{overflow-wrap:anywhere;white-space:normal;padding:6px}
#inst-list td button{margin:2px}
#pnl-ctrl .hier{overflow-y:auto;min-width:0}
#pnl-ctrl .hier>div:last-child{gap:14px!important}
#pnl-ctrl .hier label{font-size:13px!important}
#pnl-ctrl .hier .btn-grn{margin-top:6px}
#pnl-ctrl .hier .inp{width:100%}
#pnl-scanner .scan_controls{display:grid;grid-template-columns:minmax(150px,200px) minmax(100px,380px) auto auto auto;justify-content:start;align-items:stretch}
#pnl-scanner .scan_controls :is(select,button,input){width:100%;min-height:var(--control);max-height:none}
#pnl-scanner #scan-status{color:var(--muted);margin:0 7px}
#pnl-scanner #scan-count{padding-right:7px}
#pnl-scanner .scan_row{max-height:none;min-height:46px}
#pnl-loops{overflow:auto}
#pnl-loops>div:first-child,#pnl-ftrack>div:first-child{gap:8px;flex-wrap:wrap}
#loop_filter{flex:1;max-width:460px;margin-left:auto}
#loops-list .loop-row{padding:9px;gap:10px}
#pnl-calls .calls_toolbar{background:#202020;padding:7px 10px}
#pnl-calls .calls_search{background:var(--bg)}
#pnl-calls .calls_options{max-height:46%;overflow-y:auto;flex:none}
#pnl-calls .calls_options summary{cursor:pointer}
#pnl-lua .ws-bar{height:auto;min-height:calc(var(--control) + 10px);gap:4px;padding:5px 7px}
#pnl-lua .ws-bar>*{flex-shrink:0;margin:0}
#pnl-lua .ws-stabs{flex-wrap:wrap;height:auto;overflow:visible}
#pnl-lua .ws-stab{flex:1 1 auto;padding:6px;min-height:var(--control);justify-content:center}
#pnl-lua .ws-stab.active{border-bottom-color:var(--focus);color:#fff;background:#294438}
#pnl-lua .ws-actions{min-height:calc(var(--control) + 6px);height:auto;gap:3px}
#pnl-lua .ws-empty{flex-direction:column;gap:12px;pointer-events:auto}
#pnl-lua .ws-out-hdr{height:auto;min-height:calc(var(--control) + 6px)}
#pnl-lua #lua-output{resize:vertical;max-height:60%;min-height:48px}
#lua-output[hidden]{display:none!important}
#pnl-lua{--ed_bg:#1e1e1e;--ed_fg:#d4d4d4;--ed_line:#858585;--ed_sel:#264f78;--ed_bar:#252526;--ed_edge:#3c3c3c}
#pnl-lua .ws-bar{background:var(--ed_bar);border-bottom:1px solid var(--ed_edge)}
#pnl-lua .ws-title{font-weight:600;letter-spacing:.02em;margin:0 6px 0 2px}
#pnl-lua .ws-pos{color:var(--ed_line);font:12px var(--mono);padding:0 8px;white-space:nowrap}
#pnl-lua #lua-examples{width:auto;min-width:104px;flex:none}
#pnl-lua .ws-tabs{background:var(--ed_bar);border-bottom:1px solid var(--ed_edge)}
#pnl-lua .ws-tab{background:#2d2d2d;color:#a0a0a0;border-right:1px solid var(--ed_bg);border-bottom:0;border-top:2px solid transparent}
#pnl-lua .ws-tab.active{background:var(--ed_bg);color:#fff;border-top-color:#3794ff}
#pnl-lua .ws-edit,#pnl-lua .hl-wrap,#pnl-lua .ws-gutter{background:var(--ed_bg)}
#pnl-lua .ws-gutter{color:var(--ed_line);border-right:1px solid var(--ed_edge)}
#pnl-lua .hl-pre{color:var(--ed_fg)}
#lua-editor{caret-color:#aeafad}
#lua-editor::selection{background:var(--ed_sel)}
#pnl-lua #lua-hl .c-cm{color:#6a9955;font-style:italic}
#pnl-lua #lua-hl .c-st{color:#ce9178}
#pnl-lua #lua-hl .c-kw{color:#c586c0}
#pnl-lua #lua-hl .c-nm{color:#b5cea8}
#pnl-lua #lua-hl .c-gl{color:#4ec9b0}
#pnl-lua #lua-hl .c-fn{color:#dcdcaa}
#pnl-lua #lua-hl .c-op{color:#d4d4d4}
#pnl-lua .ws-out-hdr{background:var(--ed_bar);border-top:1px solid var(--ed_edge);border-bottom:1px solid var(--ed_edge);color:#cccccc;text-transform:uppercase;letter-spacing:.06em;font-size:11px}
#pnl-lua #lua-output{background:var(--ed_bg);color:#f0f0f0;font:13px/1.5 var(--mono)}
#pnl-lua .ac-pop{background:#252526;border:1px solid #454545;box-shadow:0 6px 18px #000a}
#pnl-lua .ac-item.sel{background:#04395e;color:#fff}
#pnl-lua .ac-item .k{color:#75beff}
#pnl-mgr>div,#pnl-info>div{width:100%;max-width:1080px;margin-inline:auto;flex-shrink:0}
#pnl-mgr>div{padding:16px!important;gap:14px!important}
#pnl-mgr>div:nth-child(2)>div{min-height:40px}
#pnl-mgr input[type=checkbox]{width:18px;height:18px;accent-color:#417a5b}
#pnl-mgr #mgr-output:empty:after{content:'No output from a startup script.';color:var(--muted)}
#pnl-info .map_heading{color:var(--muted);background:#262626;padding:9px}
#pnl-info #runtime-info-methods{flex:1;min-height:100px;max-height:none!important}
#pnl-info .runtime_info_row{padding:9px 12px}
#pnl-info .runtime_info_row:nth-child(even){background:#222}
#pnl-settings.active{display:grid!important;grid-template-columns:repeat(2,minmax(0,520px));align-items:start;justify-content:center;align-content:start;gap:16px;padding:18px}
#pnl-settings form{width:100%;margin:0;border:1px solid var(--edge)}
#pnl-settings form .ue_title{background:#242424;padding:12px;min-height:44px}
#pnl-settings form label{padding:10px 12px;min-height:46px;border-bottom:1px solid #282828}
#pnl-settings details{grid-column:1/-1;color:var(--muted);overflow-wrap:anywhere}
#pnl-settings .btn{padding-inline:14px}
#signal_tools{display:none}
#signal-stage .signal-empty{line-height:1.6;padding:80px 24px 12px}
.signal-empty>div{max-width:440px}
.signal-empty code{color:#99d3b1}
.signal-hud{gap:6px;padding:7px 10px}
@media(max-width:900px),(pointer:coarse){
 :root{--control:42px;--dock_height:52px;--bar_height:50px}
 body #ue_return{padding:4px;gap:4px}
 #ue_return #ue_windows:after{display:none}
 #ue_return #view_title{font-size:14px;text-align:center}
 #ue_return button{padding-inline:8px}
 .modal-box .modal-hdr,.call-editor .modal-hdr{flex-shrink:0}
 #pnl-settings.active{grid-template-columns:minmax(0,560px);padding:8px}
 #pnl-lua .ws-title{display:none}
 #pnl-lua .ws-bar .btn{padding-inline:8px}
 #pnl-lua .ws-out-hdr{min-height:36px}
 #pnl-lua .ws-out-hdr button{min-height:34px}
 #pnl-lua .ws-side{max-width:min(420px,100%)}
 #pnl-scanner .scan_controls{grid-template-columns:repeat(6,minmax(0,1fr));gap:6px}
 #pnl-scanner .scan_controls label,#pnl-scanner .scan_controls input{grid-column:span 3}
 #pnl-scanner .scan_controls button{grid-column:span 2;justify-content:center}
 #pnl-scanner .scan_controls button .bnm-symbol,#pnl-scanner .scan_controls button svg{display:none!important}
 #pnl-ftrack #ftrack-status{order:3;flex:1 0 100%}
 #pnl-ftrack #ftrack-filter{width:100%!important;order:4;flex:1 0 100%}
 #pnl-ftrack>div:first-child>span:first-child{margin-right:auto}
 #pnl-loops #loop_filter{order:4;flex:1 0 100%}
 #pnl-loops>div:first-child{padding:8px!important}
 #pnl-loops>div:first-child span{margin-right:auto}
 #pnl-calls .calls_toolbar .btn,#pnl-calls .calls_toolbar .inp{min-height:40px;max-height:none}
 #signal-stage #signal_tools{display:block}
 #signal-stage .signal-hud{align-items:center;max-height:75%;overflow-y:auto}
 #signal-stage .signal-hud .signal-status{flex:1;min-width:0}
 #signal-stage .signal-hud:not(.expanded)>:not(.signal-status,#signal_tools){display:none}
 #signal-stage .signal-hud.expanded>.signal-status{flex-basis:60%}
 #signal-stage .signal-hud.expanded .btn{flex-grow:1}
}
@media(max-width:620px){
 #view_list{grid-template-columns:minmax(0,1fr)}
 #ue_menu.view_box{width:96vw;max-height:94dvh}
 .modal-box .btn{white-space:normal}
 #pnl-mgr>div{padding:11px!important}
 #pnl-mgr #mgr-autopath{flex-basis:100%!important}
 #pnl-mgr #mgr-run{width:100%}
 #inst-list .table{table-layout:auto}
 #inst-list .table button{display:block;width:100%}
 #app-sidebar{max-width:100vw}
 #pnl-settings form label{gap:6px}
}
@media(max-height:500px){
 :root{--bar_height:36px;--dock_height:40px;--control:32px}
 #pnl-calls.active{overflow:auto}
 #pnl-calls #calls-log{min-height:110px}
 #pnl-scanner #scan-list{min-height:110px}
 #pnl-scene .scene-mgr{overflow-y:auto}
}
#pnl-native{--nv_bg:#161616;--nv_bar:#232323;--nv_edge:#3a3a3a;--nv_row:#1c1c1c;--nv_sel:#2c4a66;--nv_hit:#6b4e12;--nv_mut:#8d8d8d;--nv_ins:#e8e8e8;--nv_reg:#e05f5f;--nv_addr:#9b9b9b;--nv_call:#74c0fc;--nv_jump:#f4c06b;--nv_ret:#ff8f8f;--nv_nop:#6d6d6d;--nv_str:#7be0a0}
#pnl-native .native_bar{background:var(--nv_bar);border-bottom:1px solid var(--nv_edge);gap:3px;padding:3px 5px}
#pnl-native .native_bar .btn{min-height:28px;padding:2px 9px;background:transparent;border:1px solid transparent;color:var(--fg)}
#pnl-native .native_bar .btn:hover{background:#333;border-color:var(--nv_edge)}
#pnl-native .native_run{color:#8fe08f}
#pnl-native .native_sep{width:1px;align-self:stretch;margin:3px 4px;background:var(--nv_edge);flex:none}
#pnl-native .native_hex_toggle{display:inline-flex;align-items:center;gap:4px;color:var(--nv_mut);font-size:12px}
#pnl-native .native_info{display:flex;justify-content:space-between;gap:10px;padding:3px 10px;background:#1b1b1b;border-bottom:1px solid var(--nv_edge);font:12px var(--mono);color:var(--nv_mut);white-space:nowrap;overflow:hidden}
#pnl-native .native_info #native_info_name{color:#cfe3ff;overflow:hidden;text-overflow:ellipsis}
#native_rows tr.native_changed td:nth-child(4){color:#ffd27a;background:#c4831926}
#pnl-native .native_info #native_info_state.paused{color:#ffcf66}
#pnl-native .native_info #native_info_state.armed{color:#8fe08f}
#native_status{background:var(--nv_bar);border-top:1px solid var(--nv_edge);border-bottom:0;order:9;font:12px var(--mono);padding:3px 10px!important;color:var(--nv_mut)}
#native_rows{background:var(--nv_bg);font:13px/1.35 var(--mono)}
#native_rows table{border-spacing:0!important;white-space:nowrap}
#native_rows th{background:var(--nv_bar);color:var(--nv_mut);font:11px system-ui;letter-spacing:.05em;text-transform:uppercase;line-height:2;border-bottom:1px solid var(--nv_edge);text-align:left}
#native_rows td{padding:0 8px;height:22px;border-right:0;border-bottom:1px solid #1f1f1f;vertical-align:middle}
#native_rows tr:nth-child(even){background:transparent}
#native_rows tbody tr:hover{background:#26303a}
#native_rows tr.native_selected{background:var(--nv_sel);box-shadow:none}
#native_rows tr.native_selected td:first-child{box-shadow:inset 3px 0 #5aa7ff}
#native_rows td:nth-child(2) .btn,#native_rows td:nth-child(3) .btn{color:var(--nv_addr)!important;min-height:0;padding:0}
#native_rows td:nth-child(4){color:#7d7d7d!important;font-size:12px}
#native_rows td:nth-child(5){color:var(--nv_ins);min-width:240px}
#native_rows td:nth-child(6){color:var(--nv_mut)}
#native_rows .native_call{background:transparent;color:var(--nv_call)}
#native_rows .native_jump{background:transparent;color:var(--nv_jump)}
#native_rows .native_ret{color:var(--nv_ret)}
#native_rows .native_nop{color:var(--nv_nop)}
#native_rows td .native_bp{width:18px;height:18px;min-height:0!important;padding:0!important;border-radius:50%;line-height:16px;text-align:center;color:#c94d4d;font-size:13px}
#native_rows tr.native_hit td{background:var(--nv_hit)}
#native_rows tr.native_entry td:nth-child(2){box-shadow:inset 0 1px #3d6b9a}
#native_rows .native_flow{color:var(--nv_mut)}
#native_layout #native_context{background:#1a1a1a;border-left:1px solid var(--nv_edge);padding:0}
#native_layout #native_context>*{margin-left:10px;margin-right:10px}
#native_layout #native_context h4{margin:10px 0 4px;padding:3px 8px;background:var(--nv_bar);color:var(--nv_mut);font:600 11px system-ui;letter-spacing:.06em;text-transform:uppercase}
#native_layout #native_heading{margin:10px;color:#cfe3ff;font-size:13px;font-weight:600}
.native_regs_grid{display:grid;grid-template-columns:auto 1fr;gap:1px 12px;font:12px var(--mono);padding:2px 4px}
.native_regs_grid .reg_name{color:var(--nv_reg);text-align:right}
.native_regs_grid .reg_value{color:#e8e8e8;overflow-wrap:anywhere;cursor:pointer}
.native_regs_grid .reg_value:hover{background:#2a2a2a}
.native_regs_grid .reg_value.changed{color:#ff6b6b}
.native_regs_grid .reg_value.zero{color:#707070}
.native_regs_grid .reg_note{grid-column:2;color:var(--nv_mut);font-size:11px;margin-top:-1px}
.native_flags{display:flex;gap:10px;font:12px var(--mono);padding:2px 6px;flex-wrap:wrap}
.native_flags span{color:#707070}.native_flags span.on{color:#ffd166}
.native_frames{font:12px var(--mono);padding:2px 4px}
.native_frames button{display:block;width:100%;text-align:left;background:none;border:0;color:var(--nv_call);padding:2px 4px;cursor:pointer;font:inherit}
.native_frames button:hover{background:#2a2a2a}
.native_frames .depth{color:var(--nv_mut);margin-right:8px}
#pnl-native .native_tabs{background:var(--nv_bar)}
#pnl-native .native_tabs button[aria-pressed=true]{background:var(--nv_bg);border-color:var(--nv_edge);box-shadow:inset 0 2px #5aa7ff}
@media(max-width:900px){#pnl-native .native_bar .btn{min-height:40px}}
#native_views{display:none}
#pnl-native .native_tabs select{background:#242424;color:var(--fg)}
body #ue_windows_dock{flex:none!important;min-width:42px;width:42px;font-size:19px}
#pnl-lua .close_files{padding:9px}
#ue_menu .view_tools button{background:#333}
#app_notice[hidden],#lua-output[hidden]{display:none!important}
#pnl-ftrack #ftrack-status{min-width:150px}
#pnl-scanner .scan_controls label select{width:100%;max-width:none}
@media(max-width:900px),(pointer:coarse){
 #pnl-native .native_tabs button[data-view]{display:none}
 #native_views{display:block;width:40%;min-width:108px;max-width:180px;flex:0 1 43%;padding:5px}
 #native_find{min-width:82px}
 #native_query{min-width:68px}
 #pnl-lua .ws-toggle.close_files{display:block}
 #pnl-lua .ws-bar>.btn{padding-inline:7px}
 #pnl-lua .ws-bar .chip{padding-inline:5px}
 #pnl-lua .ws-bar .btn .bnm-symbol,#pnl-lua .ws-bar .btn svg{display:none!important}
 #pnl-lua .ws-bar{flex-wrap:wrap;max-height:112px;overflow-y:auto}
 #pnl-lua .ws-bar span:empty{display:none}
 #pnl-lua .ws-bar>button,#pnl-lua .ws-bar>label{flex:1}
}
@media(min-width:861px){#pnl-lua .ws-toggle.close_files{display:none}}
@media(max-height:500px){
 #pnl-lua .ws-bar{flex-wrap:nowrap;overflow-x:auto}
 #pnl-lua .ws-edit{min-height:44px}
 #pnl-lua #lua-output{max-height:24%}
 #pnl-lua .ws-tabs{min-height:28px}
}
</style>
<style>@font-face{font-family:"Material Symbols Outlined";font-style:normal;font-weight:500;font-display:block;src:url(data:font/woff2;base64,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) format("woff2")}.bnm-symbol{display:none}.symbols-ready.show_icons .bnm-symbol{display:inline-block;margin-right:5px;pointer-events:none;font:500 17px/1 'Material Symbols Outlined'!important;font-feature-settings:'liga';vertical-align:middle}.symbols-ready.show_icons .bnm-symbol+svg.ui_icon{display:none!important}</style></head>
<body>
<header id="ue_return">
  <button id="ue_windows" title="Find a window (Ctrl+K)">Windows</button>
  <strong id="view_title">Scene</strong>
  <button id="view_guide" onclick="show_guide()" title="Help for this window (F1)">Help</button>
  <button onclick="switch_tab('code');toggle_sidebar(true)" >Assemblies</button>
</header>
<dialog id="ue_menu" class="view_box" aria-label="Windows">
  <div class="view_top"><input id="view_search" type="search" class="inp" placeholder="Find a window or task" aria-label="Find a window or task"><button class="btn" onclick="ue('menu').close()">Close</button></div>
  <div id="view_list"></div>
  <div class="view_tools"><button onclick="toggle_live_sync()">Live</button><button onclick="open_dump()">Dump scene</button><button onclick="toggle_freeze()">Toggle Freeze</button><button onclick="load_scene(true)">Refresh</button><button onclick="load_scene(true,true)">Full hierarchy</button><button onclick="download_dump()">C# dump</button><button onclick="download_dummy_dlls()">Dummy DLLs</button><button onclick="open_rewind_dump()">Full Game Analysis</button><button onclick="open_metadata_dump()">Offline C# + DLLs</button></div>
</dialog>
<dialog id="view_help" class="view_box" aria-labelledby="help_title">
  <div class="view_top"><h2 id="help_title"></h2><button class="btn" onclick="this.closest('dialog').close()">Close</button></div>
  <section></section>
  <a target="_blank" rel="noopener noreferrer">Read the documentation ↗</a>
</dialog>
<dialog id="value_box" class="view_box" aria-labelledby="value_title">
  <form method="dialog">
    <h2 id="value_title"></h2><label for="value_input"></label><input id="value_input" class="inp" autocomplete="off">
    <div><button type="button" class="btn" onclick="this.closest('dialog').close()">Cancel</button><button type="submit" class="btn btn-grn" value="apply">Apply</button></div>
  </form>
</dialog>
<div id="app_notice" role="alert" hidden><span></span><button class="btn" aria-label="Dismiss" onclick="this.parentElement.hidden=true">×</button></div>
<div class="sidebar-overlay" id="sidebar-overlay" onclick="toggle_sidebar(false)"></div>
<div class="toolbar">
  <button class="btn btn-ic mobile-only" aria-label="Assemblies and search" onclick="toggle_sidebar(true)">Menu</button>
  <button class="btn btn-ic desktop-menu" title="Toggle assemblies" onclick="document.getElementById('app-sidebar').classList.toggle('hidden')">Menu</button>
  <div class="brand"><span>BNM Explorer</span><span class="badge">)HTML";

    const char k_html_b[] = R"HTML( asm</span></div>
  <span style="flex:1;"></span>
  <input type="text" class="srch" id="gSearch" placeholder="Search" onkeyup="do_search(event)">
  <details class="export"><summary>Export</summary><div>
  <label class="dump-advanced-toggle" title="Collect live field snapshots and generate method pseudocode; requires the Unity main thread"><input type="checkbox" id="dump-advanced"> Advanced Dump</label>
  <button class="btn" onclick="download_dump()" title="Download dump.cs"> C# dump</button>
  <button class="btn" onclick="download_dummy_dlls()" title="Download DummyDll assemblies for dnSpyEx and ILSpy"> Dummy DLLs</button>
  <button class="btn" id="rewind-launcher" onclick="open_rewind_dump()" title="Recover and view C# offline on your computer"> Rewind</button>
  </div></details>
</div>
<dialog id="rewind-panel" class="call-editor" oncancel="event.preventDefault();close_rewind_dump()" style="width:min(580px,94vw);max-height:88dvh;overflow:auto">
  <div style="display:flex;align-items:center;gap:8px"><strong id="rewind-title" style="flex:1">Full Game Analysis</strong><button class="btn" onclick="close_rewind_dump()" title="Keep analysis running in this tab">Close</button></div>
  <div style="display:flex;gap:8px;margin-bottom:8px" role="group" aria-label="Recovery input mode">
    <button id="rewind-automatic" class="btn btn-grn" aria-pressed="true" onclick="rewind_set_input_mode('automatic')">Automatic</button>
    <button id="rewind-manual" class="btn" aria-pressed="false" onclick="rewind_set_input_mode('manual')">Manual</button>
  </div>
  <div id="rewind-auto-description"><button type="button" class="btn" id="rewind-pair">Wi-Fi code</button> <output id="rewind-pair-result"></output></div>
  <div id="rewind-manual-fields" style="display:none;grid-template-columns:repeat(auto-fit,minmax(180px,1fr));gap:8px">
    <label>APK<input id="rewind-apk" type="file" class="inp" accept=".apk" onchange="rewind_input_changed('apk')"></label>
    <label>ARM64 binary<input id="rewind-binary" type="file" class="inp" accept=".so" onchange="rewind_input_changed('pair')"></label>
    <label>Metadata<input id="rewind-metadata" type="file" class="inp" accept=".dat" onchange="rewind_input_changed('pair')"></label>
    <label>Unity version<input id="rewind-unity" class="inp" placeholder="Auto (APK) or exact version"></label>
  </div>
  <div style="display:grid;grid-template-columns:repeat(auto-fit,minmax(140px,1fr));gap:8px">
    <label>Assemblies<input id="rewind-assembly" class="inp" value="*" placeholder="* or DLLs separated by commas" oninput="rewind_sync_scope()"></label>
    <label>Type filter<input id="rewind-type-filter" class="inp" placeholder="All types"></label>
    <label>Mode<select id="rewind-mode" class="inp"><option value="full">Full</option><option value="fast" selected>Fast</option><option value="turbo">Turbo · skip inline recovery</option><option value="dump">Dump.cs + Dummy DLLs</option></select></label>
  </div>
  <details id="rewind-picker" ontoggle="if(this.open)rewind_list_scope()">
    <summary>Choose assemblies · <span id="rewind-scope-count">All</span></summary>
    <div style="display:flex;gap:6px;align-items:center">
      <input class="inp" id="rewind-scope-search" placeholder="Search DLLs" oninput="rewind_sync_scope()" style="flex:1;min-width:60px">
      <button class="btn" onclick="rewind_set_scope('*')">All</button>
      <button class="btn" onclick="rewind_set_scope('')">None</button>
      <button class="btn" onclick="rewind_list_scope()">Reload</button>
    </div>
    <div id="rewind-scope-list" style="max-height:22vh;overflow:auto;display:grid;gap:2px"></div>
  </details>
  <div><button id="rewind-start" class="btn btn-grn" disabled onclick="start_rewind_recovery()">Recover ZIP</button><button id="rewind-cancel" class="btn" disabled onclick="cancel_rewind_recovery()">Cancel</button> <label>Workers <select class="inp" id="rewind-workers"><option value="0">Auto</option><option>1</option><option>2</option><option>4</option><option>6</option><option>8</option><option>12</option><option>16</option><option>24</option><option>32</option><option>48</option><option>64</option><option>96</option><option>128</option></select></label> <label><input id="rewind-reuse" type="checkbox" checked> Reuse cache</label></div>
  <progress id="rewind-progress" max="100" value="0" style="width:100%;height:8px" aria-label="Current recovery phase progress"></progress>
  <p id="rewind-progress-label">Not started</p>
  <p id="rewind-methods" hidden></p>
  <p id="rewind-recovery-status" role="status">Checking embedded engine…</p>
  <p>Close keeps analysis running in this tab. Share a finished analysis with Save ZIP. Import cache ZIP only from a trusted source.</p>
  <details id="rewind-sources"><summary>Recovered files</summary>
    <p id="rewind-cache-status" role="status">Checking local cache…</p>
    <div><button class="btn" id="rewind-cache-download" disabled onclick="rewind_download_cached()">Save ZIP</button><button class="btn" id="rewind-clear" onclick="rewind_clear_cache()">Clear local cache</button></div>
    <div style="display:flex;gap:8px;flex-wrap:wrap">
      <label style="flex:1;min-width:180px">Import cache ZIP<input type="file" class="inp" id="rewind-import" accept=".zip" onchange="rewind_import_zip(this)"></label>
      <label style="flex:1;min-width:180px">Output folder<input type="file" class="inp" webkitdirectory multiple onchange="rewind_load_files(this)"></label>
      <label style="flex:1;min-width:180px">Files<input type="file" class="inp" accept=".cs,.tsv,.json" multiple onchange="rewind_load_files(this)"></label>
    </div>
    <input id="rewind-filter" class="inp" placeholder="Filter assembly / class / file path" oninput="rewind_filter_files()">
    <select id="rewind-files" class="inp" size="5" aria-label="Recovered files" onchange="rewind_open_selected()"></select>
    <p id="rewind-status" role="status">No files.</p>
    <textarea id="rewind-preview" aria-label="Recovered source (read only)" readonly wrap="off" style="height:min(30vh,270px);resize:vertical" spellcheck="false"></textarea>
  </details>
</dialog>
<div class="workspace">
  <div class="sidebar" id="app-sidebar">
    <div class="side-hdr">
      <div class="side-tab active" data-t="classes" onclick="side_tab('classes')"> Assemblies</div>
      <div class="side-tab" data-t="search" onclick="side_tab('search')"> Search</div>
      <button class="btn btn-ic mobile-only" style="height:auto;border:none;" aria-label="Close assemblies" onclick="toggle_sidebar(false)">X</button>
    </div>
    <div class="side-pane active" id="side-classes">
      <div class="side-tools">
        <input class="inp" id="tree-q" placeholder="Assembly-CSharp.dll/Photon/Player" oninput="tree_filter_input()">
        <button class="btn" onclick="open_rewind_dump()">Recovered sources · local</button>
        <div class="hint">Assembly / namespace / type · first 3,000 matches</div>
      </div>
      <div class="tree-wrap" id="tree-root"></div>
    </div>
    <div class="side-pane" id="side-search">
      <div class="side-tools">
        <input class="inp" id="msearch-q" placeholder="Name or Class.member" oninput="ms_input()">
        <input class="inp" id="msearch-path" placeholder="Scope: assembly/namespace/class (optional)" oninput="ms_input()">
        <div class="chips">
          <span class="chip k-class on" id="chip-class" onclick="ms_chip('class')"><span class="sq"></span>Class</span>
          <span class="chip k-method on" id="chip-method" onclick="ms_chip('method')"><span class="sq"></span>Method</span>
          <span class="chip k-field on" id="chip-field" onclick="ms_chip('field')"><span class="sq"></span>Field</span>
          <span class="chip k-property on" id="chip-property" onclick="ms_chip('property')"><span class="sq"></span>Property</span>
        </div>
        <div class="hint" id="msearch-status"></div>
      </div>
      <div class="vlist" id="msearch-list"></div>
    </div>
  </div>
<div class="main-area">
    <div id="inspect_nav" role="tablist"></div>
    <div class="tabs">
      <button class="btn" id="ue_windows_dock" title="Previous window" aria-label="Previous window" onclick="switch_tab(previous_view)">←</button>
      <button class="tab active" onclick="switch_tab('scene')" id="tab-scene"> Scene</button>
      <button id="inspector_home" class="tab" onclick="switch_tab(inspector_page)">Inspector</button>
      <button class="tab" onclick="switch_tab('code')" id="tab-code"> Class</button>
      <button class="tab" onclick="switch_tab('inst')" id="tab-inst"> Instances</button>
      <button class="tab" onclick="if(cur_cls&&(insp.cls!==cur_cls||insp.ns!==cur_ns||insp.asm!==cur_asm))open_static_controller();else switch_tab('ctrl')" id="tab-ctrl"> Inspector</button>
      <button class="tab" onclick="switch_tab('scanner')" id="tab-scanner"> Scanner</button>

      <button class="tab" onclick="switch_tab('native')" id="tab-native"> Native</button>
      <button class="tab" onclick="switch_tab('calls')" id="tab-calls"> Calls</button>
      <button class="tab" onclick="switch_tab('loops')" id="tab-loops"> Loops</button>
      <button class="tab" onclick="switch_tab('lua')" id="tab-lua"> Lua</button>
      <button class="tab" onclick="switch_tab('ftrack')" id="tab-ftrack"> Freeze</button>
      <button class="tab" onclick="switch_tab('mgr')" id="tab-mgr"> Manager</button>
      <button class="tab" onclick="switch_tab('signal')" id="tab-signal">Signal</button>
      <button class="tab" onclick="switch_tab('info')" id="tab-info">Game Info</button>
      <button class="tab" onclick="switch_tab('settings')" id="tab-settings">Settings</button>
    </div>

    <div id="boot-banner" style="display:none;background:var(--red);border-bottom:1px solid var(--red2);padding:6px 12px;align-items:center;gap:8px;color:#f0d6b8;font-weight:600;">
      <span style="flex:1;">Game is frozen at startup — hooks can be installed now. Don't touch the device screen while frozen.</span>
      <span id="boot-banner-t" style="font-family:var(--mono);color:#ffffff;"></span>
      <button class="btn btn-grn" id="mgr-banner-resume" onclick="mgr_resume()">Resume game</button>
      <button class="btn" onclick="switch_tab('mgr')">Details</button>
    </div>

    <div class="panel" id="pnl-ftrack" style="padding:0;flex-direction:column;">
      <div style="background:var(--bg3);padding:8px 12px;border-bottom:1px solid var(--brd);display:flex;gap:6px;align-items:center;flex-wrap:wrap;">
        <span style="font-weight:700;">Blocked actions</span>
        <span id="ftrack-status" role="status" style="color:var(--fg-dim);font-size:12px;flex:1;">Enable Freeze in Scene to track blocked attempts</span>
        <input class="inp" id="ftrack-filter" placeholder="Caller, action or target" oninput="ftrack_render()" style="width:160px;">
        <button class="btn" onclick="ftrack_poll()"> Refresh</button>
        <button class="btn btn-red" id="ftrack-clear" onclick="ftrack_clear()"> Clear</button>
      </div>
      <div id="ftrack-list" style="flex:1;overflow:auto;background:var(--bg);"></div>
    </div>

    <div class="panel active" id="pnl-scene">
      <div class="scene-mgr">
        <section class="ue hier">
  <div class="ue_title"><span>Scene hierarchy</span><button class="minimize" onclick="this.parentElement.parentElement.classList.toggle('fold')">—</button></div>
  <div class="hier-hdr">
            <div class="hier-title-row">
              <span class="hier-title">Scene explorer</span>
              <div class="hier-btns">
                <button class="btn btn-live" id="btn-live-sync" onclick="toggle_live_sync()" title="Toggle live auto sync"><span class="pulse-dot off" id="live-dot"></span> Live</button>
                <button class="btn btn-dump" id="btn-dump" onclick="open_dump()" title="Dump entire scene: GameObjects, components, fields"> Dump</button>
                <button class="btn btn-freeze" id="btn-freeze" onclick="toggle_freeze()" title="Block Destroy and scene changes"> <span id="freeze-lbl">Freeze</span></button>
                <button class="btn" onclick="load_scene(true)" title="Reload Scene">Refresh</button>
              </div>
            </div>
            <input type="search" class="inp" id="sceneSearch" placeholder="Search loaded branches" oninput="schedule_scene_filter()">
            <span id="scene-error" role="status"></span>
          </div>

  <div class="ue_line" style="flex-wrap:wrap;height:auto;min-height:30px"><button data-icon="scene" id="read-hierarchy" onclick="load_scene(true)">Read hierarchy</button><button onclick="load_scene(true,true)" title="Include persistent objects. This may pause the game.">Full hierarchy</button><button data-icon="calls" id="ue_scene_live" onclick="toggle_live_sync()">Live</button><button data-icon="dump" onclick="open_dump()">Dump</button><button data-icon="ftrack" onclick="toggle_freeze()">Freeze</button></div>
  <div class="tree-wrap" id="scene-tree"></div>
</section>
<section class="ue insp">
  <div class="ue_title"><span title="Windows">Inspector</span><button class="ue_expand" onclick="this.textContent=this.closest('.scene-mgr').classList.toggle('expanded')?'Restore':'Expand'">Expand</button><button class="close_all" onclick="ue_close()">Close all</button><button class="minimize" onclick="this.parentElement.parentElement.classList.toggle('fold')">—</button></div>
  <div class="ue_chips" id="ue_chips"></div>
  <div id="scene-reference" role="status"></div>
  <div id="scene-insp" class="ue_scroll"><div class="view_empty"><strong>Inspect a GameObject</strong><p>Select an object from the hierarchy or Object Search to see its components.</p><button onclick="ue_focus('scene-tree')">Open hierarchy</button></div></div>
  <div id="ue_info" hidden>
    <div class="ue_line" id="ue_type"></div>
    <div class="ue_line"><button class="btn btn-sm" data-icon="highlight" onclick="highlight_one(this,ue_active.go||ue_active.component.addr)">Highlight</button><button class="btn btn-sm" data-icon="clear" onclick="clear_highlight(this)">Clear</button><button class="btn btn-sm" data-icon="copy" onclick="ue_copy_reference(false)">Copy address</button><button class="btn btn-sm" data-icon="code" onclick="ue_copy_reference(true)">Copy Lua</button></div>
    <details class="ue_identity"><summary>Object details</summary><div class="ue_line"><span class="label" data-icon="assembly">Assembly</span><span id="ue_asm"></span></div>
    <div class="ue_line"><span class="label">Name:</span><input id="ue_name" readonly><button class="dark" data-icon="scene" onclick="inspect_go(selected_go_addr)" id="ue_go">GameObject</button><span class="label">Instance ID:</span><span id="ue_id"></span></div></details>
    <div class="ue_line"><input placeholder="Find a member" aria-label="Filter members" id="ue_filter" oninput="ue_render()"><button class="tint" data-icon="refresh" onclick="ue_refresh()">Refresh</button><label><input id="ue_auto" type="checkbox">Auto-update</label></div>
    <div class="ue_line" id="ue_scope"><button>All</button><button class="scope_on">Instance</button><button>Static</button><label class="prop" data-icon="prop"><input type="checkbox" checked>Property</label><label class="field" data-icon="field"><input type="checkbox" checked>Field</label><label class="method" data-icon="method"><input type="checkbox" checked>Method</label></div>
  </div>
  <div id="ue_members" class="ue_scroll" hidden></div>
</section>
<section class="ue ue_console">
  <div class="ue_title"><span title="Windows">Lua Console</span><button class="minimize" onclick="this.parentElement.parentElement.classList.toggle('fold')">—</button></div>
  <div class="ue_code"><pre id="ue_highlight" aria-hidden="true"></pre><textarea id="ue_editor" aria-label="Hierarchy Lua console" autocomplete="off" autocapitalize="off" spellcheck="false" wrap="off"></textarea><div class="ue_pop" id="ue_popup" hidden></div></div>
  <div class="ue_bar"><button class="compile" onclick="ue_compile()">Compile</button><button class="light" onclick="ue_reset()">Reset</button><select aria-label="Help" onchange="if(this.value)window.open(this.value,'_blank','noopener');this.selectedIndex=0"><option value="">Help</option><option value="https://silenterased.github.io/BNMExplorer/">LuaBNM</option><option value="https://silenterased.github.io/BNMExplorer/llms.txt">llms.txt</option></select><label><input type="checkbox" id="ue_ctrl" checked>Compile on Ctrl+R</label><label><input type="checkbox" id="ue_suggest" checked>Suggestions</label><label><input type="checkbox" id="ue_indent" checked>Auto-indent</label></div>
  <section class="ue_log_box">
    <div class="ue_title"><span title="Windows">Log</span><button class="minimize" onclick="this.parentElement.parentElement.classList.toggle('fold')">—</button></div>
    <div id="ue_log" class="ue_scroll"></div>
    <div class="ue_bar"><button class="light" onclick="ue('log').textContent=''">Clear</button><button class="dark" onclick="ue_file()">Open Log File</button><label><input type="checkbox" id="ue_debug">Log Unity Debug?</label></div>
  </section>
</section>
<section class="ue ue_search">
  <div class="ue_title"><span>Object search</span><button class="minimize" onclick="this.parentElement.parentElement.classList.toggle('fold')">—</button></div>
  <div class="ue_line"><span>Searching for:</span><select id="ue_kind" onchange="ue_search()"><option>UnityObject</option><option>GameObject</option><option>Component</option></select></div>
  <div class="ue_line"><span>Class filter:</span><input id="ue_class" autocomplete="off"><select id="ue_tools" aria-label="Object tools" onchange="ue_tool(this.value);this.selectedIndex=0"><option value="">Tools</option><option value="pin">Bookmark search</option><option value="clear">Clear bookmarks</option><option value="snapshot">Snapshot names</option><option value="compare">Compare with snapshot</option><option value="lua">Copy Lua search</option></select></div>
  <div class="ue_line"><button onclick="ue_bounds(true)">Clear boxes</button><span>Name contains:</span><input id="ue_contains" oninput="ue_results()"></div>
  <div class="ue_pop" id="ue_classes" hidden></div>
  <div id="ue_results" class="ue_scroll"></div>
</section>

      </div>
    </div>

    <div class="panel code-view" id="pnl-code"><div class="view_empty"><strong>Find a class</strong><p>Choose an assembly and a type to see its declaration. Search accepts class and member names.</p><button class="btn" onclick="toggle_sidebar(true)">Browse classes</button></div></div>

    <div class="panel" id="pnl-inst" style="padding:0">
      <div class="scene-mgr">
        <div class="hier" style="width:100%;border:none;">
          <div class="hier-hdr"><span style="font-weight:700;">Class Instances</span></div>
          <div class="tree-wrap" id="inst-list" style="padding:10px;">Select a class in the explorer to view live instances</div>
        </div>
      </div>
    </div>

    <div class="panel" id="pnl-ctrl" style="padding:0">
      <div class="scene-mgr">
        <div class="hier" style="width:310px;">
          <div class="hier-hdr"><span style="font-weight:700;">Target Object</span></div>
          <div style="padding:10px;display:flex;flex-direction:column;gap:8px;">
            <div>
              <label for="ctrl-addr" style="color:var(--fg-dim);display:block;margin-bottom:3px;font-weight:600;">Address</label>
              <div style="display:flex;gap:4px;">
                <input class="inp" id="ctrl-addr" spellcheck="false" value="0x0">
                <button class="btn btn-blu" onclick="open_ctrl_instance_picker()" title="Pick live instance">Pick instance</button>
              </div>
            </div>
            <div style="display:flex;align-items:center;gap:6px;">
              <input type="checkbox" id="ctrl-static" onchange="document.getElementById('ctrl-addr').disabled=this.checked;if(this.checked)document.getElementById('ctrl-addr').value='0x0';">
              <label for="ctrl-static" style="color:var(--fg-dim);font-weight:600;">Static (no instance)</label>
            </div>
            <div><label for="ctrl-asm" style="color:var(--fg-dim);display:block;margin-bottom:3px;font-weight:600;">Assembly</label><input class="inp" id="ctrl-asm" placeholder="Assembly-CSharp.dll"></div>
            <div><label for="ctrl-ns" style="color:var(--fg-dim);display:block;margin-bottom:3px;font-weight:600;">Namespace</label><input class="inp" id="ctrl-ns" placeholder="Optional namespace"></div>
            <div><label for="ctrl-cls" style="color:var(--fg-dim);display:block;margin-bottom:3px;font-weight:600;">Class</label><input class="inp" id="ctrl-cls" placeholder="Class name"></div>
            <button class="btn btn-grn" style="justify-content:center;" onclick="load_controller()">Inspect target</button>
          </div>
        </div>
        <div class="insp" id="ctrl-insp"><div style="padding:30px;text-align:center;color:var(--fg-dim);"><strong>Inspect an object</strong><p>Pick a live instance or enter a class and address. For a static member, select Static.</p><button class="btn" onclick="switch_tab('inst')">Browse instances</button></div></div>
      </div>
    </div>

    <div class="panel" id="pnl-loops" style="padding:10px;flex-direction:column;gap:6px;">
      <div style="display:flex;justify-content:space-between;align-items:center;background:var(--bg3);padding:8px 12px;border-radius:var(--rad-md);border:1px solid var(--brd);">
        <span style="font-weight:700;">Active loops</span>
        <input class="inp" type="search" id="loop_filter" placeholder="Filter by class, field or target" oninput="loops_render()">
        <button class="btn" onclick="refresh_loops_ui()">Refresh</button>
        <button class="btn btn-red" id="loops-stop-all" disabled onclick="remove_all_loops()"> Stop All</button>
      </div>
      <div id="loops-status" role="status"></div>
      <div id="loops-list" style="margin-top:6px;"></div>
    </div>

    <div class="panel" id="pnl-scanner" style="flex-direction:column;gap:10px;padding:12px;overflow:auto">

      <div class="scan_controls">
        <label><select aria-label="Comparison" id="scan-mode" onchange="scan_sync_controls()"><option value="exact">Exact value</option><option value="bytes">Byte signature</option><option value="any">All numbers</option><option value="changed">Changed</option><option value="same">Unchanged</option></select></label>
        <input id="scan-value" aria-label="Value or bytes" placeholder="Numeric value" onkeydown="if(event.key==='Enter')scanRun(scanEl('first').disabled&& !scanEl('next').disabled)">
        <button class="btn btn-grn" data-icon="scanner" id="scan-first" onclick="scanRun(false)">First scan</button>
        <button class="btn" data-icon="refresh" id="scan-next" disabled onclick="scanRun(true)">Refine</button>
        <button class="btn" id="scan-stop" disabled onclick="scanController?.abort()">Stop</button>
      </div>
      <div id="scan-status" role="status">Choose a comparison and enter a value to begin.</div>
      <div class="scan_results_bar"><input id="scan-filter" aria-label="Filter results" placeholder="Filter results" oninput="scan_schedule_render()"> <span id="scan-count"></span></div>
      <div id="scan-list" tabindex="0" aria-label="Scanner results"></div>
    </div>

    <div class="panel" id="pnl-native" style="flex-direction:column;min-height:0">
      <div class="native_bar">
        <button class="btn" aria-label="Back" title="Back (Alt+Left)" onclick="native_step(-1)">←</button>
        <button class="btn" aria-label="Forward" title="Forward (Alt+Right)" onclick="native_step(1)">→</button>
        <input id="native_query" class="inp" placeholder="Go to: Class.Method, 0x address or libil2cpp.so+RVA (Ctrl+G)" aria-label="Method or address" onkeydown="if(event.key==='Enter')native_open(this.value)">
        <button class="btn" onclick="native_open(native_el('query').value)">Go</button>
        <span class="native_sep"></span>
        <button class="btn native_run" id="native_run" title="Resume (F9)" onclick="native_command('resume')">Run</button>
        <button class="btn" id="native_pause_btn" title="Break on the next call (F12)" onclick="native_command('pause')">Pause</button>
        <button class="btn" title="Read the current instructions and trace state" onclick="native_refresh(true)">Refresh</button>
        <button class="btn" title="Trace calls without pausing (F7)" onclick="native_command('hook')">Trace</button>
        <button class="btn" title="Remove the breakpoint (Shift+F2)" onclick="native_command('stop')">Clear</button>
        <span class="native_sep"></span>
        <button class="btn" id="native_actions" onclick="native_menu_open()">Actions ⋮</button>
      </div>
      <div class="native_bar native_tabs">
        <select id="native_views" class="inp" aria-label="Native view" onchange="this.parentElement.querySelector('[data-view='+this.value+']').click()"></select>
        <button class="btn" data-view="cpu" onclick="native_cpu()">CPU</button>
        <button class="btn" data-view="methods" onclick="native_list(0)">Methods</button>
        <button class="btn" data-view="analysis" onclick="native_panel('analysis')">Notes</button>
        <button class="btn" data-view="game" onclick="native_game()">Game analysis</button>
        <button class="btn" data-view="strings" onclick="native_analyze('strings')">Strings</button>
        <button class="btn" data-view="xrefs" onclick="native_analyze('xrefs')">References</button>
        <button class="btn" data-view="debug" onclick="native_panel('debug')">Registers</button>
        <button class="btn" data-view="patch" onclick="native_panel('patch')">Patch</button>
        <label class="native_hex_toggle"><input id="native_hex" type="checkbox" onchange="native_render()"> Hex only</label>
        <input class="inp" id="native_find" placeholder="Filter loaded rows" oninput="native_filter()">
      </div>
      <dialog id="native_menu" aria-label="Instruction actions" onclick="if(event.target===this||event.target.closest('button'))this.close()">
        <button class="btn" onclick="native_panel('analysis')">Analysis &amp; bookmarks</button>
        <button class="btn" onclick="native_panel('debug')">Breakpoint &amp; registers</button>
        <button class="btn" onclick="native_panel('patch')">Patch tools</button>
        <button class="btn" onclick="native_analyze('strings')">Method strings</button>
        <button class="btn" onclick="native_analyze('xrefs')">References</button>
        <button class="btn" onclick="native_note()">Edit note</button>
        <button class="btn" onclick="native_line_copy('address')">Copy address</button>
        <button class="btn" onclick="native_line_copy('offset')">Copy RVA</button>
        <button class="btn" onclick="native_line_copy('instruction')">Copy instruction</button>
        <button class="btn">Close</button>
      </dialog>
      <div id="native_info" class="native_info" aria-live="polite"><span id="native_info_name">No method open</span><span id="native_info_state"></span></div>
      <div id="native_status" role="status" style="padding:8px">ARM64. Select an indexed method in libil2cpp.so. Patches last until restored or the game restarts.</div>
      <div class="native_layout" id="native_layout">
        <div id="native_rows" style="overflow:auto;min-height:0;font:13px monospace"><div class="native_empty"><strong>ARM64 disassembly</strong><p>Open a method from Inspector or search by name or address.</p><button class="btn" onclick="native_list(0)">Browse methods</button></div></div>
        <input id="native_split" type="range" min="25" max="60" value="34" aria-label="Inspector width" oninput="native_el('layout').style.setProperty('--dock',this.value+'%')" hidden>
        <section id="native_context" hidden>
          <button class="btn" style="float:right" onclick="native_abort();native_panel('')">Back to CPU</button>
          <strong id="native_heading"></strong>
          <div id="native_name"></div>
          <div id="native_analysis"><p id="native_capture"></p>
          <button class="btn" onclick="native_capture()">Check Calls</button>


          <button id="native_pseudo" hidden class="btn" onclick="native_analyze('pseudo')">Pseudocode</button>
          <button class="btn" onclick="native_analyze('export')">Export JSON</button>
          <button class="btn" onclick="native_abort()">Cancel</button>

          <button class="btn" onclick="native_note()">Note selected row</button>
          <button class="btn" onclick="native_notes()">Bookmarks</button>
          <div id="native_result" aria-live="polite"></div>
          </div>
          <div id="native_debug" hidden>
          <div id="native_watch"></div>
          <details><summary>Entry breakpoint</summary>
          <input class="inp" id="native_condition" placeholder="Optional x1==0x10" style="width:100%">
          <button class="btn" onclick="native_command('hook')">Trace</button>
          <label><input id="native_allow_main" type="checkbox">Allow Unity pause</label>
          <button class="btn" onclick="native_command('pause')">Pause next · 3s</button>
          <button class="btn" onclick="native_command('resume')">Resume</button>
          <button class="btn" onclick="native_command('stop')">Stop</button>
          </details>
          <details><summary>Arguments</summary>
          <select class="inp" id="native_slot" aria-label="Integer argument"></select>
          <input class="inp" id="native_value" placeholder="Unsigned or hex" style="width:100%">
          <button class="btn" onclick="native_command('set')">Set while paused</button>
          </details>
          <h4>Registers</h4>
          <div id="native_regs_grid" class="native_regs_grid"></div>
          <pre id="native_regs" hidden></pre>
          <h4>Flags</h4>
          <div id="native_flags" class="native_flags"></div>
          <details><summary>Vector registers</summary><pre style="white-space:pre-wrap" id="native_vectors"></pre></details>
          <h4>Call stack</h4><div id="native_frames_list" class="native_frames"></div><pre id="native_frames" hidden></pre>
          </div>
          <div id="native_patch" hidden><h4>Patch</h4>
          <textarea class="inp" id="native_asm" oninput="native_preview(false)" placeholder="add x0, x1, #4" style="width:100%"></textarea>
          <div id="native_preview_result" role="status" style="font:12px monospace;white-space:pre-wrap"></div>
          <button class="btn" onclick="native_preview()">Assemble to hex</button>
          <input id="native_patch_at" oninput="native_preview(false)" class="inp" style="width:100%" placeholder="Click a row" aria-label="Patch address">
          <input id="native_patch_hex" class="inp" style="width:100%" placeholder="Hex: 1F 20 03 D5" aria-label="Patch bytes">
          <button class="btn" onclick="native_patch('nop')">NOP</button>
          <button class="btn" onclick="native_patch('ret')">ret</button>
          <button class="btn" onclick="native_patch('true')">true</button>
          <button class="btn" onclick="native_patch('false')">false</button>
          <button class="btn" onclick="native_patch(document.getElementById('native_patch_hex').value)">Write hex</button>
          <button class="btn" onclick="native_restore(document.getElementById('native_patch_at').value)">Restore</button>
          <button class="btn" onclick="native_restore('all')">Restore all</button>
          <button class="btn" onclick="native_patches()">Active patches</button>
          <div id="native_patches"></div>
          </div>
        </section>
      </div>
    </div>
    <div class="panel" id="pnl-calls" style="padding:0;flex-direction:column;">
      <div class="calls_toolbar">
        <button class="btn btn-grn" id="calls-scene-btn" onclick="calls_toggle_scene()">Watch scene</button>
        <label title="0 = unlimited">Limit <input class="inp" id="calls-capacity" type="number" min="0" step="1" value="64" aria-label="Method limit, zero for unlimited"><small>0 = ∞</small></label>
        <label title="Ignore first keeps methods observed during the first seconds muted until Resume. Delay start waits before scanning."><select class="inp" id="calls-start-mode" aria-label="Watch startup"><option value="mute" selected>Ignore first</option><option value="delay">Delay start</option></select> <input class="inp" type="number" min="0" max="86400" step="1" id="calls-seconds" value="0" aria-label="Seconds to ignore"> s</label>
        <button class="btn" id="calls-pause-btn" onclick="calls_toggle_pause()">Pause</button>
        <button class="btn" id="calls-clear" onclick="calls_clear()">Clear</button>
        <button class="btn" onclick="calls_show_methods()">Methods</button>

        <button class="btn" onclick="calls_download()" title="Save visible calls as JSON">Export log</button>
        <button class="btn btn-red" onclick="calls_unwatch(0)">Stop all</button>
      </div>
      <details class="calls_options"><summary>Filters, limits &amp; diagnostics</summary>
        <div class="calls_toolbar">
          <input class="inp" id="scene_classes" maxlength="512" placeholder="Scene classes (comma-separated)" title="Exact class names, with or without namespace. Blank includes all scripts. Scene watch skips constructors, Awake, OnEnable, OnDisable, OnDestroy and frame updates." style="width:235px">
          <label style="display:flex;gap:4px;align-items:center;font-size:12px;" title="Hook components of objects that appear later"><input type="checkbox" id="calls-auto" checked> Include new scripts</label>
          <input class="inp" id="calls-ns" placeholder="Namespace" style="width:110px;">
          <input class="inp" id="calls-cls" placeholder="Class" style="width:130px;">
          <button class="btn" onclick="calls_watch()"> Watch class</button>
        </div><div class="calls_toolbar">
          <span>Rate/s per method</span><input class="inp" id="calls-limit" type="number" min="0" max="100000" required aria-label="Rate per method" value="1000" onchange="calls_config()" style="width:70px;">
          <span title="Total capture budget per second. Zero disables the combined limit.">Total/s</span><input class="inp" id="calls-total-limit" type="number" min="0" max="100000" required aria-label="Total rate" value="6000" onchange="calls_config()" style="width:72px;">
          <label>Device rows <input class="inp" id="calls-retention" type="number" min="100" max="50000" required value="20000" onchange="calls_config()" style="width:82px"></label>
          <button class="btn" onclick="calls_reasons(0)">Skipped methods</button>
          <button class="btn" onclick="calls_export_details(this)">Diagnostics</button>
        </div>
        <div class="calls_coverage"><strong id="calls-feed" role="status">Connecting…</strong> <span id="calls-log-coverage"></span></div>
      </details>
      <div class="calls_toolbar calls_search">
        <input class="inp" id="calls-filter" placeholder="Filter calls, args or thread" oninput="calls_render()" style="width:150px;">
        <label style="display:flex;gap:4px;align-items:center;"><input type="checkbox" id="calls-follow" onchange="calls_render()" checked> Follow</label>
        <label title="Keep the newest matching call per method"><input type="checkbox" id="calls-latest" onchange="calls_render()"> Latest per method</label>
        <span id="calls-status">Idle</span><span id="calls-status-state" role="status"></span>
      </div>
      <div class="callers" id="calls-callers" style="display:none;"></div>
      <dialog id="calls-detail" class="call-editor">
        <header><strong></strong><button class="btn" onclick="this.closest('dialog').close()">Close</button></header>
        <small></small><pre></pre>
      </dialog>
      <div class="call_heading"><span>Time (s)</span><span style="flex:1">Class · Method (arguments)</span><button class="btn" onclick="calls_show_methods(true)">Ignored</button></div>
      <div id="calls-log" style="flex:1;overflow:auto;background:var(--bg);"></div>
    </div>

    <div class="panel" id="pnl-lua" style="padding:0;flex-direction:column;">
      <div class="ws-bar">
        <button class="btn ws-toggle" title="Workspace files" onclick="ws_toggle_sidebar()">Files</button>
        <span class="ws-title">LuaBNM</span>
        <button class="btn btn-grn" onclick="ws_run()" title="Run the open file (Ctrl+Enter)">Run</button>
        <label class="chip on" id="run-main-chip" onclick="this.classList.toggle('on');ws_run_main=this.classList.contains('on')" title="Run chunks on the game main thread so Unity calls are safe"><span class="sq"></span>Main thread</label>
        <button class="btn btn-red" onclick="stop_lua()">Stop</button>
        <button class="btn btn-red" onclick="reset_lua()" title="Close the Lua state and start clean">Reset</button>
        <select class="inp" id="lua-examples" aria-label="Insert an example" onchange="lua_example(this.value);this.selectedIndex=0"><option value="">Examples</option></select>
        <span style="flex:1;"></span>
        <span class="ws-pos" id="ws-pos" aria-live="off">Ln 1, Col 1</span>
        <button class="btn" onclick="ws_import_click()">Import ZIP</button>
        <button class="btn" onclick="ws_export()">Export ZIP</button>
        <button class="btn btn-blu" onclick="ws_save_device()">Save on device</button>
        <input type="file" id="ws-file-input" accept=".zip,application/zip" style="display:none;" onchange="ws_import_selected(this)">
      </div>
      <div class="ws-body">
        <div class="ws-side" id="ws-side"><button type="button" class="btn ws-toggle close_files" onclick="ws_toggle_sidebar()">Return to editor</button>
          <div class="ws-stabs">
            <div class="ws-stab active" id="ws-stab-files" onclick="ws_side_tab('files')">Workspace</div>
            <div class="ws-stab" id="ws-stab-zips" onclick="ws_side_tab('zips')">Device</div>
            <div class="ws-stab" id="ws-stab-autorun" onclick="ws_side_tab('autorun')">Autorun</div>
            <div class="ws-stab" id="ws-stab-gfiles" onclick="ws_side_tab('gfiles')">Game</div>
            <div class="ws-stab" id="ws-stab-tasks" onclick="ws_side_tab('tasks')">Tasks</div>
          </div>
          <div class="ws-pane" id="ws-files-pane">
            <div class="ws-actions">
              <span class="grow">Files</span>
              <button class="ws-ibtn" title="New file" onclick="ws_new_file()" data-ws-icon="file_add" aria-label="New file"><span class="ws-fallback">New file</span></button>
              <button class="ws-ibtn" title="New folder" onclick="ws_new_folder()" data-ws-icon="folder_add" aria-label="New folder"><span class="ws-fallback">New folder</span></button>
              <button class="ws-ibtn" title="Upload file (any type)" onclick="ws_upload_click()" data-ws-icon="upload" aria-label="Upload file (any type)"><span class="ws-fallback">Upload file</span></button>
              <button class="ws-ibtn" title="Refresh" onclick="ws_refresh()" data-ws-icon="refresh" aria-label="Refresh"><span class="ws-fallback">Refresh</span></button>
              <input type="file" multiple id="ws-upload-input" style="display:none;" onchange="ws_upload_selected(this)">
            </div>
            <button onclick="ws.sel_dir='';ws_render_tree()" id="ws-folder">Workspace /</button><div class="ws-tree" id="ws-tree"></div>
          </div>
          <div class="ws-pane" id="ws-zips-pane" style="display:none;">
            <div class="ws-actions">
              <span class="grow">Saved on device</span>
              <button class="ws-ibtn" title="Refresh" onclick="ws_refresh_zips()" data-ws-icon="refresh" aria-label="Refresh"><span class="ws-fallback">Refresh</span></button>
            </div>
            <div class="ws-tree" id="ws-zip-list"></div>
            <div class="ws-hint" id="ws-zip-path"></div>
          </div>
          <div class="ws-pane" id="ws-gfiles-pane" style="display:none;">
            <div class="ws-actions">
              <button class="ws-ibtn" title="Up" onclick="gf_up()" data-ws-icon="up" aria-label="Up"><span class="ws-fallback">Up</span></button>
              <input class="inp" id="gf-path" style="flex:1;min-width:0;font-family:var(--mono);font-size:12px;" onkeydown="if(event.key==='Enter')gf_load(this.value)">
            </div>
            <div class="ws-tree" id="gf-list" style="flex:1;"></div>
            <pre id="gf-view" style="margin:0;background:var(--bg);border-top:1px solid var(--brd);padding:6px 8px;font-family:var(--mono);font-size:12px;white-space:pre-wrap;max-height:40%;overflow:auto;display:none;"></pre>
          </div>
          <div class="ws-pane" id="ws-autorun-pane" style="display:none;overflow-y:auto;">
            <div class="ws-actions"><span class="grow">Run on every launch</span></div>
            <div style="padding:8px;display:flex;flex-direction:column;gap:8px;">
              <label style="display:flex;gap:6px;align-items:center;font-weight:600;"><input type="checkbox" id="ar-enabled" onchange="autorun_save()"> Autorun enabled</label>
              <select class="inp" id="ar-file" onchange="autorun_save()"></select>
              <div class="ws-hint" style="padding:0;" id="ar-full"></div>
              <div class="badge" id="ar-state" style="align-self:flex-start;">?</div>
              <button class="btn" onclick="autorun_use_open()"> Use open file</button>
              <button class="btn btn-blu" onclick="autorun_run()"> Run now</button>
              <div class="ws-hint" style="padding:0;">The chosen file from the Workspace tab runs once the game has started. With Freeze armed it runs after Resume.</div>
              <pre id="ar-output" style="margin:0;background:var(--bg);border:1px solid var(--brd);padding:6px 8px;font-family:var(--mono);font-size:12px;white-space:pre-wrap;max-height:160px;overflow:auto;">-</pre>
            </div>
          </div>
          <div class="ws-pane" id="ws-tasks-pane" style="display:none;overflow-y:auto;">
            <div class="ws-actions">
              <span class="grow">Lua tasks</span>
              <button class="ws-ibtn" title="Refresh tasks" onclick="ws_tasks_poll()" data-ws-icon="refresh" aria-label="Refresh tasks"><span class="ws-fallback">Refresh</span></button>
            </div>
            <div id="ws-tasks-status" class="ws-hint">Open this tab to inspect scheduled Lua callbacks.</div>
            <div id="ws-task-list" style="padding:6px;display:flex;flex-direction:column;gap:6px;"></div>
            <div class="ws-hint">Freeze pauses a scheduled callback between runs. Delete cancels that Lua task; it does not stop or freeze native game threads.</div>
          </div>
        </div>
        <div class="ws-main">
          <div class="ws-tabs" id="ws-tabs"></div>
          <div class="ws-edit">
            <pre class="ws-gutter" id="ws-gutter" aria-hidden="true"></pre>
            <div class="hl-wrap"><pre class="hl-pre" id="lua-hl" aria-hidden="true"></pre><textarea id="lua-editor" aria-label="Lua workspace editor" spellcheck="false" wrap="off" autocomplete="off" autocapitalize="off"></textarea><div class="ac-pop" id="lua-ac"></div><div class="ws-large-note" id="ws-large-note" hidden>Large file: syntax highlighting and line numbers stay on. Autocomplete is paused.</div></div>
            <div class="ws-empty" id="ws-empty"><strong>No file open</strong><button class="btn" onclick="ws_new_file()">New file</button></div>
          </div>
          <div class="ws-out-hdr">
            <span style="flex:1;">Output</span>
            <button id="output_toggle" class="btn" onclick="toggle_output()" aria-controls="lua-output" aria-expanded="true">Hide output</button>
            <button class="btn" onclick="clear_console()">Clear</button>
          </div>
          <pre id="lua-output"></pre>
        </div>
      </div>
    </div>

    <div class="panel" id="pnl-mgr" style="padding:12px;flex-direction:column;gap:8px;overflow-y:auto;">
      <div style="background:var(--bg3);padding:10px 12px;border:1px solid var(--brd);border-radius:var(--rad-md);display:flex;flex-direction:column;gap:8px;">
        <div style="display:flex;align-items:center;gap:8px;flex-wrap:wrap;">
          <span style="font-weight:700;font-size:12px;">Startup Manager</span>
          <span class="badge" id="mgr-state">?</span><span id="mgr-connection" role="status"></span>
          <span style="flex:1;"></span>
          <button class="btn btn-grn" id="mgr-resume" onclick="mgr_resume()"> Resume now</button>
        </div>
        <div style="color:var(--fg-dim);line-height:1.6;">
          Freeze on next launch waits at the startup hook when it installs early enough. Set a timeout so the game resumes if the browser disconnects.
        </div>
      </div>
      <div style="background:var(--bg2);padding:10px 12px;border:1px solid var(--brd);border-radius:var(--rad-md);display:flex;flex-direction:column;gap:8px;">
        <div style="display:flex;align-items:center;gap:8px;flex-wrap:wrap;">
          <input type="checkbox" id="mgr-hold" onchange="mgr_save()">
          <label for="mgr-hold" style="font-weight:600;">Freeze on next launch</label>
          <span style="flex:1;"></span>
          <label for="mgr-timeout" style="color:var(--fg-dim);">Timeout (sec, 0 = none)</label>
          <input class="inp" id="mgr-timeout" type="number" min="0" max="2147483647" step="1" value="0" style="width:90px;" onchange="mgr_save()">
        </div>
        <div style="display:flex;align-items:center;gap:8px;flex-wrap:wrap;">
          <input type="checkbox" id="mgr-autolua" onchange="mgr_save()">
          <label for="mgr-autolua" style="font-weight:600;">Auto Lua on launch</label>
          <input class="inp" id="mgr-autopath" aria-label="Auto Lua file" style="flex:1;min-width:160px;font-family:var(--mono);" placeholder="main.lua" onchange="mgr_save()">
          <button class="btn btn-blu" id="mgr-run" onclick="mgr_run_auto()">Test run now</button>
        </div>
      </div>
      <div style="background:var(--bg2);padding:10px 12px;border:1px solid var(--brd);border-radius:var(--rad-md);display:flex;flex-direction:column;gap:6px;">
        <div style="display:flex;gap:8px;flex-wrap:wrap;color:var(--fg-dim);font-size:12px;">
          <span id="mgr-feedback" role="status"></span><span>boots: <b id="mgr-boots" style="color:var(--fg);">0</b></span>
          <span>resumed: <b id="mgr-resumed" style="color:var(--fg);">0</b></span>
          <span>last hold: <b id="mgr-lasthold" style="color:var(--fg);">-</b></span>
          <span>config: <b id="mgr-config" style="color:var(--fg);font-family:var(--mono);">-</b></span>
        </div>
        <div id="mgr-output-title" style="color:var(--fg-dim);font-size:12px;text-transform:uppercase;letter-spacing:.5px;">Last Auto Lua output</div>
        <pre id="mgr-output" style="margin:0;background:var(--bg);border:1px solid var(--brd);padding:6px 8px;color:var(--type);font-family:var(--mono);font-size:12px;white-space:pre-wrap;max-height:200px;overflow:auto;">-</pre>
      </div>
    </div>

    <div class="panel" id="pnl-signal" style="padding:0;flex-direction:column;overflow:hidden;">
      <div class="signal-stage" id="signal-stage" tabindex="0">
        <canvas id="signal-canvas"></canvas>
        <div class="signal-empty" id="signal-empty"><div><strong>Waiting for a camera</strong><p>Open Lua and run <code>freecamera_h265.lua</code> on the main thread. Return here to view the stream.</p></div></div>
        <div class="signal-hud">
          <div class="signal-status">
            <div id="signal-status">Signal idle</div>
            <div id="signal-capture-stats" hidden></div>
          </div>
          <button class="btn" id="signal_tools" aria-expanded="false" onclick="this.setAttribute('aria-expanded',this.parentElement.classList.toggle('expanded'))">Controls</button>
          <select class="inp" id="signal-mode" aria-label="Mouse mode" onchange="signal_set_mode(this.value)" style="width:155px;height:24px;">
            <option value="locked">Centered mouse</option>
            <option value="free">Free mouse</option>
          </select>
          <button class="btn" onclick="signal_copy_lua_example()">Copy Lua example</button>
          <button class="btn" id="signal-lock" onclick="signal_toggle_lock()">Lock mouse</button>
          <button class="btn" onclick="signal_request_fullscreen()">Fullscreen</button>
          <button class="btn btn-red" onclick="signal_exit(true,true)">Exit</button>
        </div>
      </div>
    </div>

    <div class="panel" id="pnl-settings">
      <form id="ui_preferences"><span id="appearance-status" role="status"></span>
        <div class="ue_title" data-icon="settings">Appearance</div>
        <label>Interface font<select name="font"><option value="bundled">Explorer Sans</option><option value="arial">Arial</option><option value="system">System</option><option value="mono">Monospace</option></select></label>
        <label>Text size<select name="size"><option value="12">12 px</option><option value="13">13 px</option><option value="14">14 px</option><option value="15">15 px</option><option value="16">16 px</option></select></label>
        <label>Show icons<input type="checkbox" name="icons"></label>
        <div class="sample"><span class="k-field">Field</span><span class="k-property">Property</span><span class="k-method">Method</span></div>
        <button type="button" class="btn">Restore defaults</button>
      </form>
      <form id="highlight_preferences">
        <div class="ue_title" data-icon="settings">Highlight</div>
        <p>Applies to Hierarchy, Inspector, Assemblies, Instances and Object Explorer. Through-wall rendering uses GUI/Text Shader when available.</p>
        <label>Width multiplier<input name="width_multiplier" type="number" min="0.1" max="10" step="0.1" value="1" required></label>
        <label>Start width<input name="start_width" type="number" min="0" max="2" step="0.001" value="0.025" required></label>
        <label>End width<input name="end_width" type="number" min="0" max="2" step="0.001" value="0.025" required></label>
        <label>Start color<input name="start_color" type="color" value="#ff781f"></label>
        <label>Start opacity<input name="start_alpha" type="number" min="0" max="1" step="0.01" value="1" required></label>
        <label>End color<input name="end_color" type="color" value="#ff781f"></label>
        <label>End opacity<input name="end_alpha" type="number" min="0" max="1" step="0.01" value="1" required></label>
        <div class="highlight_actions"><button type="submit" class="btn btn-blu">Apply</button><button type="button" class="btn" id="highlight_defaults">Restore defaults</button></div>
        <output id="highlight_status" aria-live="polite">Using default highlight preferences.</output>
      </form>
      <details style="padding:8px"><summary>Font license</summary><pre style="white-space:pre-wrap">Format: https://www.debian.org/doc/packaging-manuals/copyright-format/1.0/
Upstream-Name: Liberation Fonts
Source: https://github.com/liberationfonts

Files: *
Copyright:
 Digitized data copyright (c) 2010 Google Corporation with Reserved Font Arimo, Tinos and Cousine.
 Copyright (c) 2012 Red Hat, Inc. with Reserved Font Name Liberation.
License: SIL-OFL-1.1
 This Font Software is licensed under the SIL Open Font License,
 Version 1.1.
 .
 This license is copied below, and is also available with a FAQ at:
 http://scripts.sil.org/OFL
 .
 SIL OPEN FONT LICENSE Version 1.1 - 26 February 2007
 .
 PREAMBLE The goals of the Open Font License (OFL) are to stimulate
 worldwide development of collaborative font projects, to support the font
 creation efforts of academic and linguistic communities, and to provide
 a free and open framework in which fonts may be shared and improved in
 partnership with others.
 .
 The OFL allows the licensed fonts to be used, studied, modified and
 redistributed freely as long as they are not sold by themselves.
 The fonts, including any derivative works, can be bundled, embedded,
 redistributed and/or sold with any software provided that any reserved
 names are not used by derivative works.  The fonts and derivatives,
 however, cannot be released under any other type of license.  The
 requirement for fonts to remain under this license does not apply to
 any document created using the fonts or their derivatives.
 .
 .
 .
 DEFINITIONS
 &quot;Font Software&quot; refers to the set of files released by the Copyright
 Holder(s) under this license and clearly marked as such.
 This may include source files, build scripts and documentation.
 .
 &quot;Reserved Font Name&quot; refers to any names specified as such after the
 copyright statement(s).
 .
 &quot;Original Version&quot; refers to the collection of Font Software components
 as distributed by the Copyright Holder(s).
 .
 &quot;Modified Version&quot; refers to any derivative made by adding to, deleting,
 or substituting ? in part or in whole ?
 any of the components of the Original Version, by changing formats or
 by porting the Font Software to a new environment.
 .
 &quot;Author&quot; refers to any designer, engineer, programmer, technical writer
 or other person who contributed to the Font Software.
 .
 .
 PERMISSION &amp; CONDITIONS
 .
 Permission is hereby granted, free of charge, to any person obtaining a
 copy of the Font Software, to use, study, copy, merge, embed, modify,
 redistribute, and sell modified and unmodified copies of the Font
 Software, subject to the following conditions:
 .
 1) Neither the Font Software nor any of its individual components,in
    Original or Modified Versions, may be sold by itself.
 .
 2) Original or Modified Versions of the Font Software may be bundled,
    redistributed and/or sold with any software, provided that each copy
    contains the above copyright notice and this license. These can be
    included either as stand-alone text files, human-readable headers or
    in the appropriate machine-readable metadata fields within text or
    binary files as long as those fields can be easily viewed by the user.
 .
 3) No Modified Version of the Font Software may use the Reserved Font
    Name(s) unless explicit written permission is granted by the
    corresponding Copyright Holder. This restriction only applies to the
    primary font name as presented to the users.
 .
 4) The name(s) of the Copyright Holder(s) or the Author(s) of the Font
    Software shall not be used to promote, endorse or advertise any
    Modified Version, except to acknowledge the contribution(s) of the
    Copyright Holder(s) and the Author(s) or with their explicit written
    permission.
 .
 5) The Font Software, modified or unmodified, in part or in whole, must
    be distributed entirely under this license, and must not be distributed
    under any other license. The requirement for fonts to remain under
    this license does not apply to any document created using the Font
    Software.
 .
 .
 .
 TERMINATION
 This license becomes null and void if any of the above conditions are not met.
 .
 .
 .
 DISCLAIMER
 THE FONT SOFTWARE IS PROVIDED &quot;AS IS&quot;, WITHOUT WARRANTY OF ANY KIND,
 EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO ANY WARRANTIES OF
 MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT
 OF COPYRIGHT, PATENT, TRADEMARK, OR OTHER RIGHT.  IN NO EVENT SHALL THE
 COPYRIGHT HOLDER BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY,
 INCLUDING ANY GENERAL, SPECIAL, INDIRECT, INCIDENTAL, OR CONSEQUENTIAL
 DAMAGES, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING
 FROM, OUT OF THE USE OR INABILITY TO USE THE FONT SOFTWARE OR FROM OTHER
 DEALINGS IN THE FONT SOFTWARE.
 .

</pre></details>
    </div>
    <div class="panel" id="pnl-info" style="padding:12px;flex-direction:column;gap:8px;overflow:auto;">
      <div style="display:flex;align-items:center;gap:8px;background:var(--bg3);padding:10px 12px;border:1px solid var(--brd);border-radius:var(--rad-md);">
        <span style="font-weight:700;">Runtime</span>
        <span style="flex:1;"></span>
        <button class="btn" id="runtime-info-refresh" onclick="runtime_info_refresh()">Refresh</button>
      </div>
      <div id="runtime-info-status" role="status" style="color:var(--fg-dim);font-size:12px;">Not loaded</div>
      <div style="display:flex;gap:8px;flex-wrap:wrap;">
        <div style="flex:1;min-width:180px;background:var(--bg2);padding:10px 12px;border:1px solid var(--brd);border-radius:var(--rad-md);">
          <div style="color:var(--fg-dim);font-size:12px;text-transform:uppercase;">Unity version</div>
          <div id="runtime-info-unity" style="font-family:var(--mono);margin-top:5px;">-</div>
        </div>
        <div style="flex:1;min-width:180px;background:var(--bg2);padding:10px 12px;border:1px solid var(--brd);border-radius:var(--rad-md);">
          <div style="color:var(--fg-dim);font-size:12px;text-transform:uppercase;">LuaBNM build</div>
          <div id="runtime-info-luabnm" style="font-family:var(--mono);margin-top:5px;">-</div>
        </div>
        <div style="flex:1;min-width:180px;background:var(--bg2);padding:10px 12px;border:1px solid var(--brd);border-radius:var(--rad-md);">
          <div style="color:var(--fg-dim);font-size:12px;text-transform:uppercase;">IL2CPP variant</div>
          <div id="runtime-info-variant" style="font-family:var(--mono);margin-top:5px;">-</div>
        </div>
      </div>
      <div style="display:flex;align-items:center;gap:8px;background:var(--bg3);padding:8px 12px;border:1px solid var(--brd);border-radius:var(--rad-md);">
        <span style="font-weight:700;">Renamed IL2CPP methods</span>
        <span id="runtime-info-count" style="margin-left:auto;color:var(--fg-dim);font-size:12px;">-</span>
      </div>
      <div class="paged_tools"><input type="search" class="inp" id="runtime-info-filter" placeholder="Filter loaded method names" oninput="runtime_info_render()"></div>
      <div class="runtime_info_row map_heading"><strong>Original name</strong><strong>Runtime name</strong></div>
      <div id="runtime-info-methods" style="background:var(--bg2);border:1px solid var(--brd);border-radius:var(--rad-md);overflow:auto;max-height:55vh;"></div>
    </div>

  </div>
</div>

<div class="modal-overlay" id="wsModal">
  <div class="modal-box" style="width:440px;" onclick="event.stopPropagation()">
    <div class="modal-hdr"><span id="wsModalTitle"></span></div>
    <div class="ws-dialog-msg" id="wsModalMsg"></div>
    <div style="padding:0 14px 10px 14px;"><input class="inp" id="wsModalInput" style="display:none;" autocomplete="off" spellcheck="false"></div>
    <div class="ws-dialog-foot">
      <button class="btn" id="wsModalCancel">Cancel</button>
      <button class="btn btn-grn" id="wsModalOk">OK</button>
    </div>
  </div>
</div>

<div class="modal-overlay" id="addCompModal" onclick="close_add_comp(event)">
  <div class="modal-box" onclick="event.stopPropagation()">
    <div class="modal-hdr">
      <span>Add Component</span>
      <button class="btn btn-red" style="padding:2px 8px;" onclick="close_add_comp()">X</button>
    </div>
    <div style="padding:8px 10px;border-bottom:1px solid var(--brd);"><input class="inp" id="addCompSearch" placeholder="Search component type..." oninput="filter_add_comp()"></div>
    <div class="modal-body" id="addCompCats">Loading...</div>
  </div>
</div>

<div class="modal-overlay" id="dumpModal" onclick="close_dump(event)">
  <div class="modal-box" style="width:900px;height:82vh;" onclick="event.stopPropagation()">
    <div class="modal-hdr">
      <span id="dumpTitle">Dump entire scene</span>
      <div style="display:flex;gap:4px;">
        <button class="btn" title="Copy displayed preview" id="dump-copy" style="padding:2px 8px;display:none;" onclick="dump_copy()"> Copy preview</button>
        <button class="btn btn-grn" id="dump-dl" style="padding:2px 8px;display:none;" onclick="dump_download()"> .txt</button>
        <button class="btn btn-org" id="dump-cancel" style="padding:2px 8px;display:none;" onclick="dump_cancel()"> Cancel</button>
        <button class="btn btn-red" style="padding:2px 8px;" onclick="close_dump()">X</button>
      </div>
    </div>
    <div id="dump-progress" style="padding:6px 12px;color:var(--fg-dim);font-size:12px;"></div>
    <pre class="dump-pre" id="dump-text"></pre>
  </div>
</div>

<div class="modal-overlay" id="calls_reasons_modal" onclick="if(event.target===this)this.classList.remove('open')">
  <div class="modal-box" style="width:min(780px,97vw)">
    <div class="modal-hdr">Watch diagnostics<button class="btn" onclick="this.closest('.modal-overlay').classList.remove('open')">Close</button></div>
    <div style="padding:10px">Inlined calls have no entry to observe. Scene watch starts from live components (N8). Watch an assembly to include plain classes. Ignore first starts after setup and adds every observed method to the ignore list until Resume. Delay start waits before scanning.</div>
    <div id="calls_totals" style="padding:8px;line-height:1.6"></div>
    <div class="calls_toolbar">
      <input class="inp" id="calls_reason_query" placeholder="Method, reason or code" aria-label="Filter refusals" oninput="calls_reason_search()">
      <button class="btn" onclick="calls_reasons(0)">Refresh</button>
      <span id="calls_match"></span>
    </div>
    <div id="calls_matches_live" style="padding:8px;max-height:18vh;overflow:auto;overflow-wrap:anywhere"></div>
    <div class="modal-body" id="calls_refusals" style="overflow-wrap:anywhere;max-height:48vh"></div>
  </div>
</div>
<div class="modal-overlay" id="callsMethodsModal" onclick="if(event.target===this)this.classList.remove('open')">
  <div class="modal-box" style="width:720px;" onclick="event.stopPropagation()">
    <div class="modal-hdr">
      <span id="callsMethodsTitle">Hooked methods</span>
      <div style="display:flex;gap:4px;">
        <button class="btn" style="padding:2px 8px;" onclick="calls_ignore_all(true)">Ignore all</button>
        <button class="btn" style="padding:2px 8px;" onclick="calls_ignore_all(false)">Unignore all</button>
        <button class="btn btn-red" style="padding:2px 8px;" onclick="document.getElementById('callsMethodsModal').classList.remove('open')">X</button>
      </div>
    </div>
    <div style="padding:6px 10px;"><label><input id="ignored_only" type="checkbox" onchange="calls_render_methods()"> Ignored only</label> <input class="inp" id="callsMethodsFilter" placeholder="Filter methods..." oninput="calls_render_methods()"></div>
    <div class="modal-body" id="callsMethodsList" style="padding:0;"></div>
  </div>
</div>

<div class="modal-overlay" id="wsPreviewModal" onclick="ws_preview_close()">
  <div class="modal-box" style="width:640px;max-width:92vw;" onclick="event.stopPropagation()">
    <div class="modal-hdr">
      <span id="ws-preview-title" style="font-family:var(--mono);font-size:12px;">preview</span>
      <div style="display:flex;gap:4px;">
        <button class="btn" id="ws-preview-dl" title="Download">Download</button>
        <button class="btn btn-red" style="padding:2px 8px;" onclick="ws_preview_close()">X</button>
      </div>
    </div>
    <div id="ws-preview-body" style="padding:16px;background:var(--bg);display:flex;align-items:center;justify-content:center;min-height:200px;"></div>
  </div>
</div>

<div class="modal-overlay" id="collModal" onclick="close_collection(event)">
  <div class="modal-box" onclick="event.stopPropagation()">
    <div class="modal-hdr">
      <span id="collTitle">Collection</span>
      <button class="btn btn-red" style="padding:2px 8px;" onclick="close_collection()">X</button>
    </div>
    <div class="modal-body" id="collList"></div>
  </div>
</div>

<div class="modal-overlay" id="instPickerModal" onclick="close_instance_picker(event)">
  <div class="modal-box" onclick="event.stopPropagation()">
    <div class="modal-hdr">
      <span id="instPickerTitle">Select Instance</span>
      <button class="btn btn-red" style="padding:2px 8px;" onclick="close_instance_picker()">X</button>
    </div>
    <div style="padding:8px 10px;border-bottom:1px solid var(--brd);display:flex;flex-direction:column;gap:6px;">
      <input class="inp" id="instPickerSearch" placeholder="Search by name or address..." oninput="filter_instance_picker()">
      <div style="display:flex;gap:6px;">
        <button class="btn btn-blu" style="flex:1;" onclick="pick_instance('0x0', 'null (0x0)')"> Null (0x0)</button>
        <button class="btn btn-grn" style="flex:1;" id="btn-pick-selected-go" onclick="pick_current_selected()"> Current Object</button>
      </div>
    </div>
    <div class="modal-body" id="instPickerList">Loading instances...</div>
  </div>
</div>

<svg style="display:none">
  <symbol id="ic-asm" viewBox="0 0 24 24"><path d="M4 6h16v2H4zm0 5h16v2H4zm0 5h16v2H4z"/></symbol>
  <symbol id="ic-ns" viewBox="0 0 24 24"><path d="M10 4H4c-1.1 0-2 .9-2 2v12c0 1.1.9 2 2 2h16c1.1 0 2-.9 2-2V8c0-1.1-.9-2-2-2h-8z"/></symbol>
  <symbol id="ic-cls" viewBox="0 0 24 24"><path d="M12 2L2 7l10 5 10-5zm0 10.5l-10-5v5.1l10 5 10-5v-5.1z"/></symbol>
  <symbol id="ic-go" viewBox="0 0 24 24"><path d="M12 2L2 7l10 5 10-5zm0 10.5l-10-5v5.1l10 5 10-5v-5.1zM2 17l10 5 10-5"/></symbol>
  <symbol id="ic-comp" viewBox="0 0 24 24"><path d="M14 2H6c-1.1 0-2 .9-2 2v16c0 1.1.9 2 2 2h12c1.1 0 2-.9 2-2V8l-6-6zm2 16H8v-2h8v2zm0-4H8v-2h8v2zm-3-5V3.5L18.5 9H13z"/></symbol>
  <symbol id="ic-play" viewBox="0 0 24 24"><path d="M8 5v14l11-7z"/></symbol>
  <symbol id="ic-loop" viewBox="0 0 24 24"><path d="M12 4V1L8 5l4 4V6c3.31 0 6 2.69 6 6 0 1.01-.25 1.97-.7 2.8l1.46 1.46A7.93 7.93 0 0 0 20 12c0-4.42-3.58-8-8-8zm0 14c-3.31 0-6-2.69-6-6 0-1.01.25-1.97.7-2.8L5.24 7.74A7.93 7.93 0 0 0 4 12c0 4.42 3.58 8 8 8v3l4-4-4-4v3z"/></symbol>
  <symbol id="ic-script" viewBox="0 0 24 24"><path d="M9.4 16.6L4.8 12l4.6-4.6L8 6l-6 6 6 6 1.4-1.4zm5.2 0l4.6-4.6-4.6-4.6L16 6l6 6-6 6-1.4-1.4z"/></symbol>
  <symbol id="ic-del" viewBox="0 0 24 24"><path d="M6 19c0 1.1.9 2 2 2h8c1.1 0 2-.9 2-2V7H6v12zM19 4h-3.5l-1-1h-5l-1 1H5v2h14V4z"/></symbol>
  <symbol id="ic-add" viewBox="0 0 24 24"><path d="M19 3H5c-1.1 0-2 .9-2 2v14c0 1.1.9 2 2 2h14c1.1 0 2-.9 2-2V5c0-1.1-.9-2-2-2zm-2 10h-4v4h-2v-4H7v-2h4V7h2v4h4v2z"/></symbol>
  <symbol id="ic-catch" viewBox="0 0 24 24"><path d="M12 2C6.48 2 2 6.48 2 12s4.48 10 10 10 10-4.48 10-10S17.52 2 12 2zm0 18c-4.42 0-8-3.58-8-8s3.58-8 8-8 8 3.58 8 8-3.58 8-8 8zm3.5-9c.83 0 1.5-.67 1.5-1.5S16.33 8 15.5 8 14 8.67 14 9.5s.67 1.5 1.5 1.5zm-7 0c.83 0 1.5-.67 1.5-1.5S9.33 8 8.5 8 7 8.67 7 9.5 7.67 11 8.5 11zm3.5 6.5c2.33 0 4.31-1.46 5.11-3.5H6.89c.8 2.04 2.78 3.5 5.11 3.5z"/></symbol>
  <symbol id="ic-save" viewBox="0 0 24 24"><path d="M17 3H5a2 2 0 0 0-2 2v14a2 2 0 0 0 2 2h14c1.1 0 2-.9 2-2V7l-4-4zm-5 16c-1.66 0-3-1.34-3-3s1.34-3 3-3 3 1.34 3 3-1.34 3-3 3zm3-10H5V5h10v4z"/></symbol>
</svg>

<script>
let cur_asm="",cur_ns="",cur_cls="";
let all_cls_cache=null;

let selected_go_addr=null;
let scene_inspect_generation=0;
let navigation_epoch=0;
let scene_reference=null;
let scene_inspect_pending=0;
let scene_load_generation=0;

let selected_go_name="";
let open_scene_nodes=new Set();
let live_sync_active=false;
let live_sync_timer=null;
let add_comp_go_addr=null;
let add_comp_data={};
let picker_target_input_id=null;
let picker_raw_instances=[];

function esc(s){
  if(s==null)return"";
  return String(s).replace(/&/g,"&amp;").replace(/</g,"&lt;").replace(/>/g,"&gt;").replace(/"/g,"&quot;").replace(/'/g,"&#039;");
}

function uid8(){return Math.random().toString(36).substr(2,8);}

function toggle_sidebar(open){
  if(open)init();
  document.body.classList.toggle('browse',open);
  let sb=document.getElementById('app-sidebar');
  let ov=document.getElementById('sidebar-overlay');
  if(open)sb.classList.remove('hidden');
  if(open===undefined)open=!sb.classList.contains('open');
  if(open){sb.classList.add('open');ov.classList.add('open');}
  else{sb.classList.remove('open');ov.classList.remove('open');}
}

let instances_request=0;
async function load_instances(){
  const request=++instances_request, selection=[cur_asm,cur_ns,cur_cls];
  const [asm,ns,cls]=selection, list=document.getElementById('inst-list');
  if(!cls){list.innerHTML='<div class="view_empty"><strong>Select a class</strong><p>Choose an assembly and a class to list its active objects.</p><button class="btn" onclick="switch_tab(&quot;code&quot;);toggle_sidebar(true)">Browse classes</button></div>';return;}
  list.textContent='Loading…';
  let data;
  try{
    const params=new URLSearchParams({a:asm,ns,n:cls});
    const response=await fetch('/api/instances?'+params);
    data=await response.json();
    if(response.ok===false||data.error||!Array.isArray(data.instances))throw Error(data.error||'Invalid response');
  }catch(error){data={error:error.message};}
  if(request!==instances_request||asm!==cur_asm||ns!==cur_ns||cls!==cur_cls)return;
  const refresh=document.createElement('button');
  refresh.className='btn btn-sm';
  refresh.textContent=data.error?'Retry':'Refresh';
  refresh.onclick=load_instances;
  if(data.error){
    list.textContent='Could not load instances: '+data.error+' ';
    list.append(refresh);
    return;
  }
  const entries=data.instances.flatMap(instance=>{
    const addr=String(instance?.addr??'');
    return /^[a-f0-9]{1,16}$/i.test(addr)&&!/^0+$/.test(addr)?[{addr,name:instance.name}]:[];
  });
  const skipped=data.instances.length-entries.length;
  const controls=document.createElement('div');
  controls.style.cssText='display:flex;flex-wrap:wrap;gap:6px;align-items:center;margin-bottom:8px';
  const filter=document.createElement('input');
  filter.className='inp';
  filter.type='search';
  filter.placeholder='Filter by name or address';
  filter.setAttribute('aria-label',filter.placeholder);
  const summary=document.createElement('span');
  summary.setAttribute('role','status');
  const clear=document.createElement('button');
  clear.className='btn btn-sm';
  clear.textContent='Clear highlight';
  clear.onclick=()=>clear_highlight(clear);
  const open_static=document.createElement('button');
  open_static.className='btn btn-blu';
  open_static.textContent='Open Static';
  open_static.onclick=open_static_controller;
  controls.append(summary,refresh,filter,clear,open_static);
  const content=document.createElement('div');
  let frame=0;
  function paint_instances(){
    const query=filter.value.trim().toLowerCase();
    const matches=query?entries.filter(entry=>(String(entry.name??'')+' 0x'+entry.addr).toLowerCase().includes(query)):entries;
    summary.textContent=matches.length+' active instances'+(skipped?' · '+skipped+' skipped':'');
    content.replaceChildren();
    if(!matches.length){content.textContent=query?'No instances match the filter.':'No active instances found.';return;}
    append_batches(content,matches,entries=>{
    let markup='<table class="table"><tr><th>Address</th><th>Name</th><th>Action</th></tr>';
    for(const entry of entries)
      markup+=`<tr><td><span class="c-nm">0x${entry.addr}</span></td><td><span class="c-st">"${esc(entry.name)}"</span></td><td><button class="btn btn-blu" onclick="open_controller('0x${entry.addr}')"> Open</button> <button class="btn btn-sm" onclick="highlight_one(this,'${entry.addr}')">Highlight</button></td></tr>`;
    content.insertAdjacentHTML('beforeend',markup+'</table>');
    });
  }
  filter.oninput=()=>{
    if(frame)return;
    frame=requestAnimationFrame(()=>{frame=0;paint_instances();});
  };
  list.replaceChildren(controls,content);
  paint_instances();
}

function open_controller(addr){
  document.getElementById('ctrl-addr').value=addr;
  document.getElementById('ctrl-asm').value=cur_asm;
  document.getElementById('ctrl-ns').value=cur_ns;
  document.getElementById('ctrl-cls').value=cur_cls;
  document.getElementById('ctrl-static').checked=false;
  document.getElementById('ctrl-addr').disabled=false;
  switch_tab('ctrl');load_controller();
}

function open_static_controller(){
  document.getElementById('ctrl-addr').value='0x0';
  document.getElementById('ctrl-asm').value=cur_asm;
  document.getElementById('ctrl-ns').value=cur_ns;
  document.getElementById('ctrl-cls').value=cur_cls;
  document.getElementById('ctrl-static').checked=true;
  document.getElementById('ctrl-addr').disabled=true;
  switch_tab('ctrl');load_controller();
}

function open_ctrl_instance_picker(){
  let cls=document.getElementById('ctrl-cls').value||'';
  let ns=document.getElementById('ctrl-ns').value||'';
  let full=ns?(ns+'.'+cls):cls;
  open_instance_picker(full||'UnityEngine.GameObject','ctrl-addr');
}

const scene_pages=new Map(),scene_requests=new Map();
let visible_rows=[],legacy_mode=false,live_cursor=0;
function merge_branch(parent,items,next){
  const previous=scene_pages.get(parent);
  const old=new Map((previous?.items||[]).map(item=>[item.addr,item]));
  let changed=!previous||items.length!==previous.items.length||!!next!==!!previous.next;
  const merged=items.map((item,index)=>{
    const prior=old.get(item.addr);
    old.delete(item.addr);
    if(!prior||prior!==previous.items[index]||prior.name!==item.name||prior.active!==item.active||prior.expand!==item.expand||prior.count!==item.count||prior.scene!==item.scene)changed=true;
    return prior?Object.assign(prior,item):item;
  });
  const removed=[...old.keys()];
  while(removed.length){
    const address=removed.pop();
    if(address===parent)continue;
    for(const child of scene_pages.get(address)?.items||[])removed.push(child.addr);
    scene_pages.delete(address);
    open_scene_nodes.delete(address);
    scene_requests.delete(address);
  }
  scene_pages.set(parent,{items:merged,next});
  return changed;
}

async function fetch_branch(parent,more=false,repaint=true){
  const token=Symbol(),previous=scene_pages.get(parent);
  if(more&&!previous?.next)return;
  scene_requests.set(parent,token);
  let page=more?previous.next:{cursor:0,scene:0};
  const items=more?previous.items.slice():[];
  const wanted=more?items.length+128:Math.max(128,items.length,previous?.items.length||0);
  try{
    do{
      const response=await fetch('/api/scene/branch?'+new URLSearchParams({parent,...page}));
      const result=await response.json();
      if(scene_requests.get(parent)!==token||legacy_mode)return;
      if(parent==='0'&&(result.fallback==='full'||result.error==='Root enumeration unavailable. Use Full.')){
        if(live_sync_active)toggle_live_sync();
        await load_scene(false,true);
        return false;
      }
      if(!response.ok||result.error)throw Error(result.error||'Scene unavailable');
      items.push(...result.nodes);
      page=result.next;
    }while(page&&items.length<wanted);
    const changed=merge_branch(parent,items,page);
    const status=document.getElementById('scene-error');
    if(status.textContent)status.textContent='';
    if(changed&&repaint)filter_scene();
    return changed?'changed':true;
  }catch(error){
    if(scene_requests.get(parent)===token){
      if(live_sync_active)toggle_live_sync();
      const status=document.getElementById('scene-error');
      status.textContent='The hierarchy stopped updating. Check that the game is running, then select Read hierarchy.';
      const copy=document.createElement('button');
      copy.textContent='Copy error details';
      copy.onclick=async()=>{
        const details=new Date().toISOString()+' /api/scene/branch '+error.message;
        try{await navigator.clipboard.writeText(details);copy.textContent='Copied'}catch{manual_copy('Copy error details',details)}
      };
      status.append(copy);
    }
    return false;
  }finally{
    if(scene_requests.get(parent)===token)scene_requests.delete(parent);
  }
}

async function load_scene(manual_reload,full=false){
  const generation=++scene_load_generation;
  legacy_mode=full;
  scene_requests.clear();
  if(!full){
    if(await fetch_branch('0')===false)return;
    if(manual_reload){
      let changed=false;
      for(const parent of [...open_scene_nodes]){
        if(generation!==scene_load_generation)return;
        if(!open_scene_nodes.has(parent))continue;
        const result=await fetch_branch(parent,false,false);
        if(result===false)break;
        changed=changed||result==='changed';
      }
      if(changed&&generation===scene_load_generation)filter_scene();
    }
    return;
  }
  try{
    const all=await fetch('/api/scene?refresh=1').then(r=>r.json());
    if(generation!==scene_load_generation)return;
    if(!Array.isArray(all))throw Error(all.error||'Scene unavailable');
    const groups=new Map(),ids=new Set(all.map(row=>row.addr));
    for(const row of all){
      const parent=ids.has(row.parent)?row.parent:'0';
      if(!groups.has(parent))groups.set(parent,[]);
      groups.get(parent).push(row);
    }
    scene_pages.clear();
    for(const [parent,items] of groups){
      for(const row of items)row.expand=groups.has(row.addr);
      merge_branch(parent,items,null);
    }
    document.getElementById('scene-error').textContent=manual_reload?'':'Using Full hierarchy. Live updates paused.';
    filter_scene();
  }catch(error){if(generation===scene_load_generation)document.getElementById('scene-error').textContent=error.message;}
}

let scene_filter_frame=0;
function schedule_scene_filter(){
  if(scene_filter_frame)return;
  scene_filter_frame=requestAnimationFrame(()=>{
    scene_filter_frame=0;
    filter_scene();
  });
}
function filter_scene(){
  const q=document.getElementById('sceneSearch').value.trim().toLowerCase();
  visible_rows=[];
  const seen=new Set();
  function visit(parent,depth){
    if(depth>128||seen.has(parent))return;
    seen.add(parent);
    const page=scene_pages.get(parent);
    if(!page)return;
    for(const item of page.items){
      const open=open_scene_nodes.has(item.addr);
      if(!q||item.name.toLowerCase().includes(q))visible_rows.push({item,depth:q?0:depth,open});
      if(item.expand&&(open||q))visit(item.addr,depth+1);
    }
    if(page.next)visible_rows.push({parent,depth});
  }
  visit('0',0);
  render_scene_reference();
  const tree=document.getElementById('scene-tree');
  tree.onscroll=()=>{
    if(!tree.scheduled)tree.scheduled=requestAnimationFrame(()=>{tree.scheduled=0;paint_scene();});
  };
  paint_scene();
}

function paint_scene(){
  const tree=document.getElementById('scene-tree');
  const height=typeof matchMedia==='function'&&matchMedia('(max-width:900px)').matches?44:25;
  const start=Math.max(0,Math.min(visible_rows.length-1,Math.floor(tree.scrollTop/height))-6);
  const end=Math.min(visible_rows.length,start+Math.ceil((tree.clientHeight||600)/height)+14);
  let html='<div style="height:'+start*height+'px"></div>';
  if(!visible_rows.length&&scene_pages.has('0'))html+='<div class="empty-pane">'+(document.getElementById('sceneSearch').value.trim()?'No matches in loaded branches.':'No objects returned by the hierarchy.')+'</div>';
  for(let i=start;i<end;i++){
    const {item,depth,open,parent}=visible_rows[i];
    if(!item){html+='<button class="btn" style="height:'+height+'px" onclick="fetch_branch(\''+parent+'\',true)">Load more</button>';continue;}
    html+=`<div class="tree-nc${selected_go_addr===item.addr?' active':''}" style="height:${height}px;padding-left:${depth*17+4}px;box-sizing:border-box" tabindex="0" role="button" data-go="${item.addr}" onclick="inspect_go('${item.addr}')"><span class="arr${open?' open':''}" ${item.expand?'role="button" tabindex="0" aria-label="Toggle children" aria-expanded="'+open+'"':''} onclick="if(!this.firstChild)return;event.stopPropagation();toggle_scene_expand('${item.addr}')">${item.expand?(open?"▼":"▶︎"):""}</span><span style="color:${item.active?"var(--text_tree)":"var(--text_dim)"}">${item.count?'<span class="dim">['+item.count+'] </span>':""}${esc(item.name)}</span></div>`;
  }
  html+='<div style="height:'+(visible_rows.length-end)*height+'px"></div>';
  if(tree.scene_markup!==html){tree.scene_markup=html;tree.innerHTML=html;}
}

async function toggle_scene_expand(address){
  if(open_scene_nodes.has(address))open_scene_nodes.delete(address);
  else{
    open_scene_nodes.add(address);
    if(!legacy_mode&&!scene_pages.has(address)&&await fetch_branch(address)===false)open_scene_nodes.delete(address);
  }
  filter_scene();
}

let insp_sig='';

let live_busy=false;
const live_interval_ms=1200;

function insp_signature(d){
  return (d.addr||'')+'|'+(d.scripts||[]).map(s=>s.addr).join(',');
}

function toggle_live_sync(){
  live_sync_active=!live_sync_active;
  document.getElementById('ue_scene_live').classList.toggle('on',live_sync_active);
  let btn=document.getElementById('btn-live-sync');
  let dot=document.getElementById('live-dot');
  if(live_sync_active){
    btn.classList.add('active');
    dot.classList.remove('off');
    live_schedule(0);
  }else{
    btn.classList.remove('active');
    dot.classList.add('off');
    if(live_sync_timer){clearTimeout(live_sync_timer);live_sync_timer=null;}
  }
}

function live_schedule(ms){
  if(live_sync_timer)clearTimeout(live_sync_timer);
  live_sync_timer=setTimeout(live_tick,ms);
}

async function live_tick(){
  live_sync_timer=null;
  if(!live_sync_active)return;
  if(live_busy){live_schedule(live_interval_ms);return;}
  live_busy=true;
  try{
    if(!document.hidden&&document.getElementById('pnl-scene').classList.contains('active')){
      if(legacy_mode)await load_scene(true);
      const parents=['0',...open_scene_nodes];
      const parent=parents[live_cursor++%parents.length];
      if(!scene_requests.has(parent))await fetch_branch(parent);
    }
    const inspected_addr=!scene_inspect_pending&&ue_active&&!ue_active.component&&!document.hidden&&document.getElementById('pnl-scene').classList.contains('active')&&selected_go_addr;
    if(inspected_addr){
      const request_id=scene_inspect_generation;
      let d=await fetch(`/api/scene/inspect?addr=${inspected_addr}`).then(r=>r.json()).catch(()=>null);
      if(request_id===scene_inspect_generation&&selected_go_addr===inspected_addr&&d&&!d.error){
        if(scene_reference?.addr===inspected_addr&&typeof d.active==='boolean'&&scene_reference.inactive===d.active){
          scene_reference.inactive=!d.active;
          render_scene_reference();
        }
        if(d.stale||!d.addr){
          clear_scene_selection(inspected_addr);
        }else if(insp_signature(d)!==insp_sig){
          let insp=document.getElementById('scene-insp');
          let ae=document.activeElement;
          if(!(ae&&insp.contains(ae)&&(ae.tagName==='INPUT'))){
            let st=insp.scrollTop;
            await inspect_go(inspected_addr,true);
            if(selected_go_addr===inspected_addr)insp.scrollTop=st;
          }
        }else{
          live_patch_inspector(d);
        }
      }
    }
  }catch(e){}
  live_busy=false;
  if(live_sync_active)live_schedule(live_interval_ms);
}

function live_color_hex(v){
  if(typeof v==='string'){try{v=JSON.parse(v);}catch(e){return null;}}
  if(!Array.isArray(v))return null;
  return '#'+[0,1,2].map(i=>Math.max(0,Math.min(255,Math.round((v[i]||0)*255))).toString(16).padStart(2,'0')).join('');
}

function live_vals(v,t){
  if(typeof v==='string'){try{v=JSON.parse(v);}catch(e){}}
  if(Array.isArray(v))return v;
  if(v&&typeof v==='object'){
    if(String(t).includes('Rect'))return [v.x,v.y,v.w,v.h];
    return [v.x,v.y,v.z,v.w];
  }
  return [v];
}

function live_set_input(el,v){
  if(document.activeElement===el)return;
  if(el.type==='checkbox'){el.checked=(v===true||v==='true');return;}
  if(el.type==='color'){let hx=live_color_hex(v);if(hx&&el.value!==hx)el.value=hx;return;}
  let s=(v===null||v===undefined)?'':String(v).replace(/^"|"$/g,'');
  if(el.value!==s)el.value=s;
}

function live_patch_inspector(d){
  let insp=document.getElementById('scene-insp');
  if(!insp)return;
  let hdr=insp.querySelector('.insp-hdr');
  if(hdr){
    let cb=hdr.querySelector('input[type=checkbox]');
    if(cb&&document.activeElement!==cb)cb.checked=!!d.active;
    let nm=hdr.querySelector('input.inp');
    if(nm&&document.activeElement!==nm&&nm.value!==d.name)nm.value=d.name||'';
  }
  if(d.transform)update_transform_inputs_live(d.transform);
  let map={};
  insp.querySelectorAll('[data-tt="script"]').forEach(el=>{
    let k=el.dataset.addr+'\u0000'+el.dataset.pid;
    (map[k]=map[k]||[]).push(el);
  });
  for(let sc of d.scripts||[]){
    let ecb=insp.querySelector(`input[data-comp="${sc.addr}"]`);
    if(ecb&&document.activeElement!==ecb)ecb.checked=!!sc.enabled;
    for(let r of sc.fields||[]){
      let els=map[sc.addr+'\u0000'+r.name];
      if(!els)continue;
      if(els.length===1)live_set_input(els[0],r.val);
      else{
        let vals=live_vals(r.val,r.type);
        els.forEach((el,i)=>live_set_input(el,vals[i]));
      }
    }
  }
}

function update_transform_inputs_live(t){
  if(!t)return;
  let pinp=document.querySelectorAll('[data-tt="transform"][data-pid="p"]');
  if(pinp.length===3&&t.p){t.p.forEach((v,i)=>{if(document.activeElement!==pinp[i])pinp[i].value=v;});}
  let rinp=document.querySelectorAll('[data-tt="transform"][data-pid="r"]');
  if(rinp.length===3&&t.r){t.r.forEach((v,i)=>{if(document.activeElement!==rinp[i])rinp[i].value=v;});}
  let sinp=document.querySelectorAll('[data-tt="transform"][data-pid="s"]');
  if(sinp.length===3&&t.s){t.s.forEach((v,i)=>{if(document.activeElement!==sinp[i])sinp[i].value=v;});}
}

function render_scene_reference(){
  const target=document.getElementById('scene-reference');
  if(!scene_reference||scene_reference.addr!==selected_go_addr){target.textContent='';return;}
  const details=[];
  if(scene_reference.inactive)details.push('Object exists and is inactive (activeSelf).');
  if(!visible_rows.some(row=>row.item?.addr===scene_reference.addr))
    details.push('Opened by reference; this object is not in the visible hierarchy.');
  if(scene_reference.component_missing)details.push('Component details are not available in Scene; reselect the object to retry.');
  target.textContent=details.join(' ');
}
function clear_scene_selection(addr){
  const key=String(addr).toLowerCase();
  ue_tabs.delete('g'+key);
  for(const [id,tab] of ue_tabs)if(String(tab.go).toLowerCase()===key)ue_tabs.delete(id);
  ue_active=null;
  selected_go_addr=null;
  selected_go_name='';
  scene_reference=null;
  insp_sig='';
  ue('info').hidden=ue('members').hidden=true;
  const panel=document.getElementById('scene-insp');
  panel.hidden=false;
  panel.textContent='GameObject unavailable or not in a loaded scene. Refresh and retry.';
  ue_chips();
  render_scene_reference();
  document.getElementById('scene-tree').scene_markup=null;
  paint_scene();
}

async function inspect_go(addr,refresh=false,component_addr='',field_name='',from_reference=false){
  addr=String(addr).replace(/^0x/i,'').toLowerCase();
  if(!/^[0-9a-f]{1,16}$/.test(addr)||/^0+$/.test(addr))return;
  if(!refresh){ue_active=null;scene_reference=null;render_scene_reference();ue('info').hidden=ue('members').hidden=true;document.getElementById('scene-insp').hidden=false;document.getElementById('scene-insp').textContent='Loading object…';}
  if(!refresh)document.querySelector('#pnl-scene .scene-mgr').classList.add('viewing');
  const requestId=++scene_inspect_generation;
  scene_inspect_pending=requestId;
  document.querySelectorAll('#scene-tree .tree-nc').forEach(e=>e.classList.remove('active'));
  let el=document.querySelector(`[data-go="${addr}"]`);
  if(el)el.classList.add('active');
  selected_go_addr=addr;
  const d=await fetch(`/api/scene/inspect?addr=${encodeURIComponent(addr)}`).then(async response=>{
    const data=await response.json();
    if(data?.error)return data;
    if(!response.ok||!data||typeof data!=='object'||Array.isArray(data))return {error:'Could not inspect the GameObject. Refresh and retry.'};
    return data;
  }).catch(()=>({error:'Could not inspect the GameObject. Refresh and retry.'}));
  if(scene_inspect_pending===requestId)scene_inspect_pending=0;
  if(requestId!==scene_inspect_generation||selected_go_addr!==addr)return;
  if(d.error){
    let msg=d.error==='timeout'?'Game thread is busy, tap the object again':esc(d.error);
    document.getElementById('scene-insp').innerHTML=`<div style="padding:30px;text-align:center;color:var(--mth);">${msg}</div>`;
    return;
  }
  if(d.stale||!d.addr){
    clear_scene_selection(addr);
    return;
  }
  selected_go_name=d.name||"GameObject";
  if(from_reference||scene_reference?.addr===addr)scene_reference={addr,inactive:d.active===false,component_missing:false};
  insp_sig=insp_signature(d);
  let h=`<div class="insp-hdr">
    <input type="checkbox" aria-label="GameObject active (activeSelf)" ${d.active?'checked':''} onchange="update_go('${d.addr}','gameobject','active',this.checked)">
    <div class="ico" style="color:var(--type)"></div>
    <input type="text" class="inp" value="${esc(d.name)}" onchange="update_go('${d.addr}','gameobject','name',this.value)">
    <button class="btn btn-grn" style="padding:4px 8px;" onclick="open_add_comp('${d.addr}')" title="Add Component"> Add</button>
    <button class="btn btn-red" style="padding:4px 8px;" onclick="delete_go('${d.addr}')" title="Delete GameObject">Delete</button>
  </div>`;
  h+=`<div class="ue_line" style="padding:4px;gap:6px"><button class="btn btn-sm" onclick="highlight_one(this,'${d.addr}')">${inspector_icon('highlight')}Highlight</button><button class="btn btn-sm" onclick="clear_highlight(this)">${inspector_icon('clear')}Clear</button><button class="btn btn-sm" onclick="ue_copy_reference(false)">${inspector_icon('copy')}Copy address</button><button class="btn btn-sm" onclick="ue_copy_reference(true)">${inspector_icon('code')}Copy Lua</button></div>`;
  if(d.component_error)h+=`<div role="status" class="component_error">${esc(d.component_error)}. Select the object again to retry.</div>`;
  if(d.transform?.addr)
    h+=build_comp_ui("Transform",true,[
      {lbl:"Position",id:"p",val:d.transform.p,type:"UnityEngine.Vector3",canWrite:true},
      {lbl:"Rotation",id:"r",val:d.transform.r,type:"UnityEngine.Vector3",canWrite:true},
      {lbl:"Scale",id:"s",val:d.transform.s,type:"UnityEngine.Vector3",canWrite:true}
    ],d.transform.addr,'transform',true);
  for(let sc of d.scripts||[])h+=build_script_comp_ui(sc,addr);
  document.getElementById('scene-insp').innerHTML=h;
  ue_game(d);
  if(component_addr){
    const component=(d.scripts||[]).find(sc=>String(sc.addr).toLowerCase()===String(component_addr).toLowerCase());
    if(component){ue('filter').value=field_name;await ue_open({key:'r'+component.addr,label:'[R] '+component.name+' "'+d.name+'"',go:d.addr,name:d.name,component});}
    else {
      if(scene_reference)scene_reference.component_missing=true;
      ue_log('Component not returned by the scene inspector; refresh the object.');
    }
  }
  render_scene_reference();
}

async function delete_go(addr){
  if(!confirm('Delete this GameObject?'))return;
  let result=await fetch('/api/scene/delete',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({addr})}).then(r=>r.json()).catch(()=>({ok:false,error:'request failed'}));
  if(!result.ok){notice('Delete failed: '+(result.error||'unknown error'));return;}
  scene_inspect_generation++;
  document.getElementById('scene-insp').innerHTML='<div style="padding:30px;text-align:center;color:var(--fg-dim);">Destroy scheduled</div>';
  selected_go_addr=null;
  scene_reference=null;
  render_scene_reference();
  await new Promise(resolve=>setTimeout(resolve,350));
  await load_scene(true);
}

async function open_add_comp(go_addr){
  add_comp_go_addr=go_addr;
  document.getElementById('addCompSearch').value='';
  document.getElementById('addCompCats').innerHTML='Loading categories...';
  document.getElementById('addCompModal').classList.add('open');
  if(!Object.keys(add_comp_data).length){
    add_comp_data=await fetch('/api/scene/addable').then(r=>r.json());
  }
  render_add_comp_cats('');
}

function render_add_comp_cats(q){
  let h='';
  for(let [cat,items] of Object.entries(add_comp_data)){
    let filtered=q?items.filter(i=>i.name.toLowerCase().includes(q)||i.full.toLowerCase().includes(q)):items;
    if(!filtered.length)continue;
    let uid=uid8();
    h+=`<div class="add-comp-cat-hdr" onclick="document.getElementById('cat-${uid}').classList.toggle('open')">${esc(cat)} <span style="opacity:.6;font-size:12px;">(${filtered.length})</span></div>`;
    h+=`<div class="add-comp-items${q?' open':''}" id="cat-${uid}">`;
    for(let item of filtered)
      h+=`<div class="add-comp-item" onclick="add_component('${esc(item.full)}')">${esc(item.name)}<span style="color:var(--fg-dim);margin-left:6px;font-size:12px;">${esc(item.full)}</span></div>`;
    h+=`</div>`;
  }
  document.getElementById('addCompCats').innerHTML=h||'<div style="padding:16px;color:var(--fg-dim);text-align:center;">No matching components found</div>';
}

function filter_add_comp(){render_add_comp_cats(document.getElementById('addCompSearch').value.toLowerCase());}

function close_add_comp(e){
  if(!e||e.target===document.getElementById('addCompModal'))
    document.getElementById('addCompModal').classList.remove('open');
}

async function add_component(full_type){
  document.getElementById('addCompModal').classList.remove('open');
  let d=await fetch('/api/scene/addcomponent',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({addr:add_comp_go_addr,type:full_type})}).then(r=>r.json());
  if(d.ok){
    inspect_go(add_comp_go_addr);
  } else notice('Failed: '+(d.error||'unknown'));
}

async function remove_component(comp_addr,go_addr){
  if(!confirm('Remove this component?'))return;
  let result=await fetch('/api/scene/removecomponent',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({addr:comp_addr})}).then(r=>r.json()).catch(()=>({ok:false,error:'request failed'}));
  if(!result.ok){notice('Remove failed: '+(result.error||'unknown error'));return;}
  await new Promise(resolve=>setTimeout(resolve,350));
  if(selected_go_addr===go_addr)inspect_go(go_addr);
}

function parse_obj_ref(v){
  let t=String(v==null?'':v).replace(/^"|"$/g,'');
  let m=t.match(/^0x([0-9A-Fa-f]+)/);
  if(!m||/^0+$/.test(m[1]))return null;
  return {addr:m[1],is_list:/\[\d+\]\)\s*$/.test(t)};
}

async function open_object_ref(raw,field_name=''){
  let addr=String(raw).replace(/^0x/i,'').split(' ')[0].toLowerCase();
  if(!/^[0-9a-f]{1,16}$/.test(addr)||/^0+$/.test(addr))return;
  const request_id=++scene_inspect_generation;
  const origin=navigation_epoch;
  scene_inspect_pending=request_id;
  let d;
  try{
    const response=await fetch(`/api/object/info?addr=${addr}`);
    const data=await response.json();
    d=!response.ok?{lookup_error:data?.error||'HTTP '+response.status}:data;
  }catch(error){d={lookup_error:'Could not reach the object inspector. Retry the reference.'};}
  if(scene_inspect_pending===request_id)scene_inspect_pending=0;
  if(request_id!==scene_inspect_generation||origin!==navigation_epoch)return;
  if(d?.lookup_error){notice(d.lookup_error);return;}
  if(!d||typeof d.ok!=='boolean'){notice(d?.error||'Object inspector returned an incomplete response. Retry the reference.');return;}
  if(!d.ok){notice(d.error||'Object unavailable. Refresh the source list and retry.');return;}
  if(d.kind==='gameobject'||d.kind==='component'){
    const owner=String(d.go||'').replace(/^0x/i,'');
    if(!/^[a-f0-9]{1,16}$/i.test(owner)||/^0+$/.test(owner)){
      notice('Object lookup succeeded, but its scene owner could not be resolved. Check that the scene is loaded and retry.');
      return;
    }
    close_collection();
    switch_tab('scene');
    await inspect_go(owner,false,d.kind==='component'?addr:'',field_name,true);
    return;
  }
  if(d.kind==='collection'||d.kind==='counted'){open_collection(addr);return;}
  close_collection();
  cur_asm=d.asm;cur_ns=d.ns;cur_cls=d.cls;
  open_controller('0x'+addr);
}

async function open_collection(addr){
  document.getElementById('collTitle').innerText='Collection 0x'+addr;
  document.getElementById('collList').innerHTML='<div style="padding:20px;text-align:center;color:var(--fg-dim);">Loading...</div>';
  document.getElementById('collModal').classList.add('open');
  let d=await fetch(`/api/collection?addr=${addr}`).then(r=>r.json()).catch(()=>null);
  if(!d||!d.ok){
    document.getElementById('collList').innerHTML=`<div style="padding:20px;text-align:center;color:var(--mth);">${esc(d&&d.error?d.error:'Failed to read collection')}</div>`;
    return;
  }
  document.getElementById('collTitle').innerText=`${d.kind} (${d.count})${d.elem?' of '+d.elem:''}`;
  if(!d.items.length){
    document.getElementById('collList').innerHTML=`<div style="padding:20px;text-align:center;color:var(--fg-dim);">${d.count>0?'Items are not listable for this collection':'Empty'}</div>`;
    return;
  }
  let h='';
  for(let it of d.items){
    let clk=it.addr?` clk" onclick="open_object_ref('${it.addr}')`:'';
    h+=`<div class="coll-row${clk}"><span class="coll-idx">${esc(it.i)}</span><span class="coll-val" title="${esc(it.v)}">${esc(it.v)}</span><span class="coll-ty">${esc(it.t)}</span>${it.addr?'':''}</div>`;
  }
  if(d.truncated)h+='<div style="padding:10px;text-align:center;color:var(--fg-dim);">Showing first 300 items</div>';
  document.getElementById('collList').innerHTML=h;
}

function close_collection(e){
  if(!e||e.target===document.getElementById('collModal'))
    document.getElementById('collModal').classList.remove('open');
}

function open_instance_picker(type_name,target_input_id){
  picker_target_input_id=target_input_id;
  document.getElementById('instPickerTitle').innerText='Select Instance: '+type_name;
  document.getElementById('instPickerSearch').value='';
  document.getElementById('instPickerList').innerHTML='<div style="padding:20px;text-align:center;color:var(--fg-dim);">Loading instances from game...</div>';
  document.getElementById('instPickerModal').classList.add('open');
  let btn_cur=document.getElementById('btn-pick-selected-go');
  if(selected_go_addr){
    btn_cur.style.display='inline-flex';
    btn_cur.innerText='Current ('+selected_go_name+')';
  }else{
    btn_cur.style.display='none';
  }
  fetch(`/api/find_instances?type=${encodeURIComponent(type_name)}`).then(r=>r.json()).then(d=>{
    picker_raw_instances=d.instances||[];
    render_instance_picker('');
  }).catch(()=>{
    document.getElementById('instPickerList').innerHTML='<div style="padding:20px;text-align:center;color:var(--mth);">Failed to query instances</div>';
  });
}

function render_instance_picker(q){
  let filtered=picker_raw_instances;
  if(q){
    filtered=filtered.filter(i=>(i.name&&i.name.toLowerCase().includes(q))||(i.addr&&i.addr.toLowerCase().includes(q)));
  }
  if(!filtered.length){
    document.getElementById('instPickerList').innerHTML='<div style="padding:20px;text-align:center;color:var(--fg-dim);">No instances found in scene memory</div>';
    return;
  }
  let h='';
  for(let i of filtered){
    let addr_hex=i.addr.startsWith('0x')?i.addr:('0x'+i.addr);
    h+=`<div class="inst-item" onclick="pick_instance('${addr_hex}','${esc(i.name)}')">
      <div style="display:flex;flex-direction:column;gap:2px;overflow:hidden;">
        <span style="font-weight:700;color:var(--fg);">${esc(i.name||'Instance')}</span>
        <span style="font-size:12px;color:var(--num);font-family:Consolas,monospace;">${addr_hex}</span>
      </div>
      <button class="btn btn-blu" style="padding:2px 8px;"> Select</button>
    </div>`;
  }
  document.getElementById('instPickerList').innerHTML=h;
}

function filter_instance_picker(){
  render_instance_picker(document.getElementById('instPickerSearch').value.toLowerCase());
}

function pick_instance(addr,name){
  if(picker_target_input_id){
    let input=document.getElementById(picker_target_input_id);
    if(input){
      input.value=addr;
      let evt=new Event('change',{bubbles:true});
      input.dispatchEvent(evt);
    }
  }
  document.getElementById('instPickerModal').classList.remove('open');
}

function pick_current_selected(){
  if(selected_go_addr){
    pick_instance(selected_go_addr.startsWith('0x')?selected_go_addr:('0x'+selected_go_addr),selected_go_name);
  }
}

function close_instance_picker(e){
  if(!e||e.target===document.getElementById('instPickerModal'))
    document.getElementById('instPickerModal').classList.remove('open');
}

function build_script_comp_ui(sc,go_addr){
  let uid=uid8();
  let is_builtin=sc.category==='builtin';
  let hdr_cls=is_builtin?'builtin-hdr':'script-hdr';
  let col=is_builtin?'var(--kw)':'var(--mth)';
  let h=`<div class="comp"><div class="comp-hdr ${hdr_cls}" onclick="toggle_comp('${uid}')">
    ${inspector_icon("component")}<input type="checkbox" ${sc.hasEnabled===false?'hidden':''} data-comp="${sc.addr}" ${sc.enabled?'checked':''} onchange="update_script_enabled('${sc.addr}',this.checked)" onclick="event.stopPropagation()" style="margin-right:4px;">

    <span style="color:${col}">${esc(sc.name)}</span>
    ${sc.ns?`<span style="opacity:.6;font-size:12px;margin-left:4px;">${esc(sc.ns)}</span>`:''}
    <span style="opacity:.4;font-size:12px;margin-left:auto;margin-right:4px;">0x${sc.addr}</span>
    <button class="btn btn-red" style="padding:2px 6px;" title="Remove" onclick="event.stopPropagation();remove_component('${sc.addr}','${go_addr}')">Remove</button>
  </div><div class="comp-body open" id="${uid}">`;
  if(!sc.fields?.length){
    h+=`<div class="row" style="padding:6px 10px;color:var(--fg-dim);">No readable fields</div>`;
  } else {
    for(let r of sc.fields){
      let da=`data-addr="${sc.addr}" data-tt="script" data-pid="${esc(r.name)}" data-vt="${esc(r.type)}" data-ip="${r.isProp?'true':'false'}" data-cns="${esc(sc.ns)}" data-ccls="${esc(sc.name)}" data-casm="${esc(sc.asm||'')}"`;
      let dis=r.canWrite===false?'disabled':'';
      h+=build_field_row(r,da,dis,true,true);
    }
  }
  return h+'</div></div>';
}

function build_comp_ui(title,is_trans,rows,target_addr,target_type,with_save,is_script){
  let uid=uid8();
  let h=`<div class="comp"><div class="comp-hdr" onclick="toggle_comp('${uid}')">${inspector_icon("component")}<span>${esc(title)}</span></div><div class="comp-body open" id="${uid}">`;
  for(let r of rows){
    let da=`data-addr="${target_addr}" data-tt="${target_type}" data-pid="${r.id||r.name||r.lbl}" data-vt="${r.type}" data-ip="${r.isProp?'true':'false'}" data-static="${r.static?'true':'false'}"`;
    let dis=r.canWrite===false?'disabled':'';
    h+=build_field_row(r,da,dis,with_save,target_type==='instance');
  }
  return h+'</div></div>';
}

function build_field_row(r,da,dis,with_save,show_loop){
  let label=r.name||r.lbl||r.id||'';
  let prefix=r.static?'<span style="color:var(--str);font-size:12px;font-weight:700;">[Static] </span>':'';
  let h=`<div class="row"><div class="lbl ${r.isProp?'k-property':'k-field'}" title="${esc(label)}">${inspector_icon(r.isProp?"prop":"field")}${prefix}${esc(label)}</div><div class="val">`;
  let t=r.type||'';
  let row_id='frow-'+uid8();

  if(t==="UnityEngine.Vector3"||t==="Vector3"){
    let v=Array.isArray(r.val)?r.val:try_parse_vec3(r.val);
    ['X','Y','Z'].forEach((l,i)=>{h+=`<div style="flex:1;display:flex;min-width:55px;"><span class="vl">${l}</span><input class="inp vec-input" type="number" step="any" value="${v[i]||0}" ${da} ${dis}></div>`;});
  } else if(t==="UnityEngine.Vector2"||t==="Vector2"){
    let v=Array.isArray(r.val)?r.val:try_parse_vec2(r.val);
    ['X','Y'].forEach((l,i)=>{h+=`<div style="flex:1;display:flex;min-width:55px;"><span class="vl">${l}</span><input class="inp vec-input" type="number" step="any" value="${v[i]||0}" ${da} ${dis}></div>`;});
  } else if(t==="UnityEngine.Quaternion"||t==="Quaternion"||t==="UnityEngine.Vector4"||t==="Vector4"){
    let v=r.val&&typeof r.val==='object'?r.val:{x:0,y:0,z:0,w:1};
    if(typeof r.val==='string'){try{v=JSON.parse(r.val);}catch(e){}}
    ['X','Y','Z','W'].forEach((l,k)=>{h+=`<div style="flex:1;display:flex;min-width:50px;"><span class="vl">${l}</span><input class="inp vec-input" type="number" step="any" value="${v[l.toLowerCase()]||0}" ${da} ${dis}></div>`;});
  } else if(t==="UnityEngine.Color"||t==="Color"){
    let v=Array.isArray(r.val)?r.val:[1,1,1,1];
    if(typeof r.val==='string'){try{v=JSON.parse(r.val);}catch(e){}}
    let hex="#"+((1<<24)+(Math.round(v[0]*255)<<16)+(Math.round(v[1]*255)<<8)+Math.round(v[2]*255)).toString(16).slice(1).padStart(6,'0');
    h+=`<input type="color" class="inp sing-input" value="${hex}" style="padding:0;height:26px;width:44px;border-radius:var(--rad-sm);" ${da} ${dis}>`;
    h+=`<span style="font-size:12px;color:var(--fg-dim);">rgba(${v.map(x=>Math.round(x*255)).join(',')})</span>`;
  } else if(t==="UnityEngine.Rect"||t==="Rect"){
    let v=r.val&&typeof r.val==='object'?r.val:{x:0,y:0,w:0,h:0};
    if(typeof r.val==='string'){try{v=JSON.parse(r.val);}catch(e){}}
    ['x','y','w','h'].forEach(k=>{h+=`<div style="flex:1;display:flex;min-width:45px;"><span class="vl">${k}</span><input class="inp vec-input" type="number" step="any" value="${v[k]||0}" ${da} ${dis}></div>`;});
  } else if(t==="UnityEngine.LayerMask"||t==="LayerMask"){
    h+=`<input class="inp sing-input" type="number" step="1" value="${r.val||0}" ${da} ${dis} style="width:80px;">`;
    h+=`<span style="font-size:12px;color:var(--fg-dim);">Layer ${r.val||0}</span>`;
  } else if(t==="System.Boolean"||t==="Boolean"||t==="bool"){
    h+=`<input type="checkbox" class="sing-input" ${(r.val===true||r.val==="true")?'checked':''} ${da} ${dis} style="width:16px;height:16px;">`;
  } else {
    let is_num=["System.Int32","Int32","int","System.Single","Single","float","System.Double","Double","double","System.Int64","Int64","long","System.UInt32","UInt32","uint","System.UInt64","UInt64","ulong","System.Byte","Byte","byte","System.Int16","Int16","short"].includes(t);
    let sv=String(r.val??'').replace(/^"|"$/g,'');
    let is_obj=!is_num&&t!=="System.String"&&t!=="String"&&t!=="string";
    h+=`<input id="${row_id}" class="inp sing-input" ${is_num?'type="number" step="any"':'type="text"'} value="${esc(sv)}" ${da} ${dis} style="min-width:80px;flex:1;">`;
    let oref=is_obj?parse_obj_ref(r.val):null;
    if(oref){
      h+=`<button class="btn" style="padding:2px 7px;" onclick="open_object_ref('${oref.addr}')" title="${oref.is_list?'Show items':'Open object'}">${ic(oref.is_list?'list':'external-link')}</button>`;
    }
    if(is_obj&&!dis){
      h+=`<button class="btn btn-blu" style="padding:2px 7px;" onclick="open_instance_picker('${esc(t)}','${row_id}')" title="Pick live instance">Pick instance</button>`;
    }
  }

  if(with_save&&!dis){
    h+=`<button class="btn btn-grn" style="margin-left:4px;padding:3px 8px;" onclick="handle_save(this)"> Set</button>`;
    if(show_loop)h+=`<button class="btn btn-org" style="padding:3px 7px;" title="Loop" onclick="prompt_loop(this)">Repeat</button>`;
  }
  h+=`</div></div>`;
  return h;
}

function try_parse_vec3(v){try{let a=JSON.parse(v);if(Array.isArray(a))return a;}catch(e){}return[0,0,0];}
function try_parse_vec2(v){try{let a=JSON.parse(v);if(Array.isArray(a))return a;}catch(e){}return[0,0];}

function toggle_comp(id){document.getElementById(id).classList.toggle('open');}

async function update_script_enabled(addr,val){
  await fetch('/api/scene/update',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({addr,type:'script',prop:'enabled',val:String(val)})});
}

async function update_go(addr,type,prop,val){
  const result=await fetch('/api/scene/update',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({addr,type,prop,val:String(val)})}).then(r=>r.json()).catch(()=>({ok:false,error:'request failed'}));
  if(!result.ok)notice(result.error||'Update rejected');
  return !!result.ok;
}

function handle_save(btn){
  let el=btn.parentElement.querySelector('.vec-input,.sing-input');
  if(el)process_save(el);
}

function get_val_from_row(el){
  if(el.classList.contains('vec-input')){
    let ins=el.parentElement.parentElement.querySelectorAll('input.vec-input');
    let vals=Array.from(ins).map(i=>i.value);
    let vt=el.getAttribute('data-vt')||'';
    if(vt.includes('Quaternion')||vt.includes('Vector4')){
      return`{"x":${vals[0]},"y":${vals[1]},"z":${vals[2]},"w":${vals[3]||1}}`;
    }
    if(vt.includes('Rect'))return`{"x":${vals[0]},"y":${vals[1]},"w":${vals[2]},"h":${vals[3]}}`;
    return`[${vals.join(',')}]`;
  } else if(el.type==='color'){
    let hx=el.value;
    return`[${parseInt(hx.substr(1,2),16)/255},${parseInt(hx.substr(3,2),16)/255},${parseInt(hx.substr(5,2),16)/255},1]`;
  } else if(el.type==='checkbox'){
    return el.checked?'true':'false';
  }
  return el.value;
}

function process_save(el){
  let val=get_val_from_row(el);
  if(el.classList.contains('vec-input'))el=el.parentElement.parentElement.querySelectorAll('input.vec-input')[0];
  dispatch_update(el,val);
  let orig=el.style.backgroundColor;
  el.style.backgroundColor='#262626';
  setTimeout(()=>{el.style.backgroundColor=orig;},350);
}

function dispatch_update(el,val){
  let tt=el.getAttribute('data-tt');
  let addr=el.getAttribute('data-addr');
  let prop=el.getAttribute('data-pid');
  let vt=el.getAttribute('data-vt');
  let is_prop=el.getAttribute('data-ip')==='true';
  let is_static=el.getAttribute('data-static')==='true';
  let cns=el.getAttribute('data-cns')||'';
  let ccls=el.getAttribute('data-ccls')||'';
  let casm=el.getAttribute('data-casm')||'';
  if(tt==='transform')update_go(addr,'transform',prop,val);
  else if(tt==='instance')update_inst_field(addr,prop,vt,is_prop,val,is_static);
  else if(tt==='script')update_script_field(addr,prop,vt,is_prop,val,cns,ccls,casm);
}

async function update_script_field(addr,name,ftype,is_prop,val,cns,ccls,casm){
  const result=await fetch('/api/scene/update',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({addr,type:'script',prop:name,prop2:name,ftype,isProp:is_prop,val:String(val),compNs:cns,compCls:ccls,compAsm:casm||''})}).then(r=>r.json()).catch(()=>({ok:false,error:'request failed'}));
  if(!result.ok)notice(result.error||'Update rejected');
  return !!result.ok;
}

async function update_inst_field(addr,name,ftype,is_prop,val,is_static){
  let asm=document.getElementById('ctrl-asm').value;
  let ns=document.getElementById('ctrl-ns').value;
  let cls=document.getElementById('ctrl-cls').value;
  await fetch('/api/instance/update',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({addr,asm,ns,cls,name,ftype,isProp:is_prop,val:String(val),isStatic:is_static?'true':'false'})});
}

async function prompt_loop(btn){
  let el=btn.parentElement.querySelector('.vec-input,.sing-input');
  if(!el)return;
  let val=get_val_from_row(el);
  if(el.classList.contains('vec-input'))el=el.parentElement.parentElement.querySelectorAll('input.vec-input')[0];
  const ms=await ask_value('Repeat update','Interval in milliseconds','100',{min:1});
  if(!ms)return;
  let interval=parseInt(ms)||100;
  let addr=el.getAttribute('data-addr');
  let tt=el.getAttribute('data-tt');
  let name=el.getAttribute('data-pid');
  let ftype=el.getAttribute('data-vt');
  let is_prop=el.getAttribute('data-ip')==='true';
  let cns=el.getAttribute('data-cns')||'';
  let ccls=el.getAttribute('data-ccls')||'';
  let casm=el.getAttribute('data-casm')||'';
  let asm=document.getElementById('ctrl-asm')?.value||'';
  let ns=document.getElementById('ctrl-ns')?.value||cns;
  let cls=document.getElementById('ctrl-cls')?.value||ccls;
  if(tt==='script'){ns=cns;cls=ccls;asm=casm;}
  btn.disabled=true;
  fetch('/api/loop/add',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({addr,asm,ns,cls,name,ftype,isProp:is_prop,val,interval})}).then(async response=>{
    const data=await response.json();
    if(!response.ok||!data.ok)throw Error(data.error||'Request failed');
    btn.style.background='var(--grn)';
    refresh_loops_ui();
  }).catch(error=>notice('Could not start loop: '+error.message)).finally(()=>{btn.disabled=false;});
}

let loops_request=0,loops_stopping_all=false,loops_have_rows=false;
let loops_items=[];
function append_batches(out,items,paint){
  out.replaceChildren();
  function batch(start){
    paint(items.slice(start,start+100),start);
    if(start+100<items.length)load_near_end(out,()=>batch(start+100));
  }
  batch(0);
}
function loops_set_stop_all(){
  document.getElementById('loops-stop-all').disabled=loops_stopping_all||!loops_have_rows;
}

async function refresh_loops_ui(){
  const status=document.getElementById('loops-status');
  const request=++loops_request;
  status.textContent='Loading active loops…';
  let loops;
  try{
    const response=await fetch('/api/loop/list',{cache:'no-store'});
    loops=await response.json();
    if(request!==loops_request)return;
    if(!response.ok||!Array.isArray(loops))throw Error('Invalid response');
  }catch(error){
    if(request===loops_request)status.textContent='Could not load active loops.'+(loops_have_rows?' Showing the last received rows.':'');
    return;
  }
  loops_items=loops.filter(loop=>loop&&loop.active!==false&&typeof loop.id==='string');
  loops_have_rows=loops_items.length>0;
  loops_set_stop_all();
  status.textContent='';loops_render();
}
function loops_render(){
  const el=document.getElementById('loops-list');
  const loops=filter_loops();
  if(!loops.length){el.innerHTML='<div style="color:var(--fg-dim);padding:14px;text-align:center;">'+(loops_items.length?'No matching loops. Try a shorter filter.':'No active loops. Scheduled Lua callbacks are in Lua > Tasks.')+'</div>';return;}
  append_batches(el,loops,items=>{
  const batch=document.createElement('div');
  batch.innerHTML=items.map(lp=>
    '<div class="loop-row"><span class="loop-id">'+esc(lp.cls)+'.'+esc(lp.name)+'<span class="loop_target">'+esc(lp.id)+'</span></span>'
    +'<span style="color:var(--str);font-family:Consolas,monospace;font-size:12px;">'+esc(lp.val)+'</span>'
    +'<span style="color:var(--fg-dim);font-size:12px;">'+esc(lp.interval)+'ms</span>'
    +'<button class="btn btn-red" style="padding:2px 8px;">Stop</button></div>'
  ).join('');
  batch.querySelectorAll('button').forEach((button,index)=>{
    const loop=items[index];
    button.setAttribute('aria-label','Stop '+loop.cls+'.'+loop.name+' ('+loop.id+')');
    button.onclick=()=>remove_loop(loop.id,button);
  });
  el.append(batch);
  });
}

async function remove_loop(id,btn){
  if(btn?.disabled)return;
  if(btn)btn.disabled=true;
  try{
    const response=await fetch('/api/loop/remove',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({id})});
    const result=await response.json();
    if(!response.ok||!result.ok)throw Error(result.error||'Request failed');
    await refresh_loops_ui();
  }catch(error){
    if(btn){btn.disabled=false;btn.textContent='Retry stop';}
    document.getElementById('loops-status').textContent='Could not stop loop: '+error.message;
  }finally{if(btn)btn.disabled=false;}
}

async function remove_all_loops(){
  if(loops_stopping_all||!loops_have_rows)return;
  loops_stopping_all=true;
  loops_set_stop_all();
  ++loops_request;
  const status=document.getElementById('loops-status');
  status.textContent='Stopping all loops…';
  try{
    const response=await fetch('/api/loop/removeall',{method:'POST',headers:{'Content-Type':'application/json'},body:'{}'});
    const result=await response.json();
    if(!response.ok||!result.ok)throw Error(result.error||'Request failed');
    await refresh_loops_ui();
  }catch(error){status.textContent='Could not stop all loops: '+error.message;}
  finally{loops_stopping_all=false;loops_set_stop_all();}
}

let rewind_files=[],rewind_input_mode='automatic',rewind_registered=null,rewind_auto_pending=false,rewind_auto_reason='',rewind_generation=0,rewind_run=0,rewind_available=false,rewind_busy=false,rewind_cache=null,rewind_cache_generation=0;
let rewind_session=null,rewind_session_owner=null,rewind_session_ready=false,rewind_session_download=false;
function rewind_el(name){return document.getElementById('rewind-'+name);}
let rewind_scope_request=0,rewind_scope_worker=null;
function rewind_set_scope(value){
  if(rewind_busy)return;
  rewind_el('assembly').value=value;
  rewind_sync_scope();
}
function rewind_scope_names(){
  return new Set(rewind_el('assembly').value.split(',').map(name=>name.trim().replace(/\.dll$/i,'').toLowerCase()).filter(Boolean));
}
function rewind_sync_scope(){
  const list=rewind_el('scope-list');
  if(!list)return;
  const names=rewind_scope_names(),query=rewind_el('scope-search').value.toLowerCase();
  rewind_el('scope-count').textContent=names.has('*')?'All':names.size+' selected';
  for(const box of list.querySelectorAll('input')){
    const name=box.value.toLowerCase();
    box.checked=names.has('*')||names.has(name);
    box.disabled=rewind_busy;
    box.parentElement.hidden=!(name+'.dll').includes(query);
  }
}
async function rewind_list_scope(){
  const request=++rewind_scope_request,list=rewind_el('scope-list');
  rewind_scope_worker?.terminate();rewind_scope_worker=null;
  if(!list)return;
  if(!rewind_el('picker').open){list.textContent='';return;}
  list.textContent='Reading assemblies…';
  try{
    let names;
    if(rewind_input_mode==='automatic'){
      const response=await fetch('/api/assemblies',{cache:'no-store'});
      if(!response.ok)throw Error('Could not read loaded assemblies');
      names=await response.json();
    }else{
      const apk=rewind_el('apk').files[0],metadata=rewind_el('metadata').files[0];
      if(!apk&&!metadata)throw Error('Choose an APK or metadata file first');
      names=await new Promise((resolve,reject)=>{
        const worker=rewind_scope_worker=new Worker('/rewind/worker.js',{type:'module'});
        worker.onerror=event=>reject(Error(event.message||'Cannot read metadata'));
        worker.onmessage=({data})=>{
          if(data.kind==='error')reject(Error(data.message));
          if(data.kind==='assemblies')resolve(data.names);
        };
        worker.postMessage({command:'list_assemblies',apk,metadata});
      });
    }
    if(request!==rewind_scope_request)return;
    const entries=[...new Set(names.map(name=>name.replace(/\.dll$/i,'')))].sort((a,b)=>a.localeCompare(b));
    if(!entries.length)throw Error('No assemblies available');
    const fragment=document.createDocumentFragment();
    for(const name of entries){
      const label=document.createElement('label'),box=document.createElement('input');
      box.type='checkbox';box.value=name;
      box.onchange=()=>{
        const chosen=rewind_scope_names();
        if(chosen.delete('*'))for(const item of entries)chosen.add(item.toLowerCase());
        const key=name.toLowerCase();
        if(box.checked)chosen.add(key);else chosen.delete(key);
        const display=new Map(entries.map(item=>[item.toLowerCase(),item]));
        rewind_set_scope([...chosen].map(item=>display.get(item)||item).join(', '));
      };
      label.append(box,' '+name+'.dll');fragment.append(label);
    }
    list.replaceChildren(fragment);rewind_sync_scope();
  }catch(error){if(request===rewind_scope_request)list.textContent=error.message;}
  finally{if(request===rewind_scope_request){rewind_scope_worker?.terminate();rewind_scope_worker=null;}}
}
function rewind_set_input_mode(mode,refresh=true){
  if(rewind_busy||!['automatic','manual'].includes(mode))return;
  rewind_input_mode=mode;
  const automatic=mode==='automatic';
  rewind_el('manual-fields').style.display=automatic?'none':'grid';
  rewind_el('auto-description').hidden=!automatic;
  rewind_el('automatic').className=automatic?'btn btn-grn':'btn';
  rewind_el('manual').className=automatic?'btn':'btn btn-grn';
  rewind_el('automatic').setAttribute('aria-pressed',String(automatic));
  rewind_el('manual').setAttribute('aria-pressed',String(!automatic));
  if(!automatic){rewind_registered=null;rewind_auto_pending=false;}
  if(refresh&&rewind_el('panel').open){rewind_check_engine();rewind_list_scope();}
}
const rewind_reason_text={
  loopback_required:'Pair this browser with the device.',
  application_context_not_registered:'Native application context was not registered.',
  jni_local_frame_failed:'Android application information could not be read.',
  application_info_unavailable:'Android application information unavailable.',
  package_path_unavailable:'Installed application path unavailable.',
  split_paths_unavailable:'Installed split paths unavailable.',
  private_cache_unavailable:'Private application cache unavailable.',
  application_registration_failed:'Native application registration failed.',
  unity_version_unavailable:'Unity version unavailable from Game Info.',
  standard_package_inputs_unavailable:'Standard binary or metadata is unavailable or invalid in the installed app.',
  package_preparation_failed:'Preparing the original application files failed.',
  worker_start_failed:'Native input worker could not start.'
};
function rewind_input_changed(kind){
  if(kind==='apk'&&rewind_el('apk').files.length){rewind_el('binary').value='';rewind_el('metadata').value='';}
  if(kind==='pair'&&(rewind_el('binary').files.length||rewind_el('metadata').files.length))rewind_el('apk').value='';
  rewind_list_scope();
}
function rewind_progress(phase,done,total){
  const progress=rewind_el('progress'),label=rewind_el('progress-label');
  const name=String(phase||'Working');
  const methods=rewind_el('methods');
  if(methods&&phase==='recover_methods'&&Number.isSafeInteger(done)&&Number.isSafeInteger(total)){
    methods.hidden=false;
    methods.textContent='Methods processed · '+done.toLocaleString()+' / '+total.toLocaleString();
  }
  if(Number.isFinite(done)&&Number.isFinite(total)&&total>0&&done>=0&&done<=total){
    const percent=done===total?100:Math.min(99.999,Math.max(done?0.001:0,Number((done/total*100).toFixed(done*100<total?3:1))));
    progress.value=percent;
    const launcher=rewind_el('launcher');if(launcher)launcher.textContent=rewind_busy?'Rewind · '+percent+'%':'Rewind';
    label.textContent=name+' · '+percent+'% ('+done.toLocaleString()+' / '+total.toLocaleString()+')';
  }else{
    progress.removeAttribute('value');
    const launcher=rewind_el('launcher');if(launcher)launcher.textContent=rewind_busy?'Rewind · Running':'Rewind';
    label.textContent=name+' · measuring…';
  }
}
async function rewind_check_engine(show_status=true){
  if(rewind_busy)return;
  const run=++rewind_run,status=rewind_el('recovery-status'),mode=rewind_input_mode;
  const check=async()=>{
    try{
      const response=await fetch('/rewind/status',{cache:'no-store',...(mode==='automatic'?{headers:{'X-BNM-Rewind-Input':'status'}}:{})});
      const result=await response.json();if(run!==rewind_run||rewind_busy||mode!==rewind_input_mode)return;
      rewind_available=response.ok&&result.enabled===true;
      rewind_registered=mode==='automatic'&&rewind_available&&result.auto_input===true&&typeof result.generation==='string'&&typeof result.unity==='string'?{generation:result.generation,unity:result.unity}:null;
      rewind_auto_pending=mode==='automatic'&&rewind_available&&!rewind_registered&&result.auto_pending===true;
      rewind_auto_reason=typeof result.auto_reason==='string'?result.auto_reason:'';
    }catch(error){if(run!==rewind_run||rewind_busy||mode!==rewind_input_mode)return;rewind_available=false;rewind_registered=null;rewind_auto_pending=false;rewind_auto_reason='';}
    rewind_el('start').disabled=!rewind_available||!rewind_session_ready;
    if(!show_status)return;
    if(!rewind_available)status.textContent='Engine unavailable. Build with -with_rewind.';
    else if(mode==='manual')status.textContent='Manual input ready.';
    else if(rewind_registered)status.textContent='Ready · Unity '+rewind_registered.unity+' · no files required.';
    else if(rewind_auto_pending)status.textContent='Preparing files…';
    else status.textContent='Automatic input unavailable. '+(rewind_reason_text[rewind_auto_reason]||'No package files.')+' Try Manual.';
    if(rewind_auto_pending&&rewind_el('panel').open)setTimeout(()=>{if(run===rewind_run&&!rewind_busy&&mode===rewind_input_mode&&rewind_el('panel').open)check();},500);
  };
  await check();
}
function rewind_session_flag(active){
  try{if(active)localStorage.setItem('bnm.rewind.active','1');else localStorage.removeItem('bnm.rewind.active');}catch{}
}
function rewind_lock_scope(locked){
  for(const field of ['assembly','type-filter','unity','mode','workers','apk','binary','metadata','reuse','import','clear']){
    const element=rewind_el(field);if(element)element.disabled=locked;
  }
  rewind_sync_scope();
  const launcher=rewind_el('launcher');if(launcher&&!locked)launcher.textContent='Rewind';
}
function rewind_detach_source(){
  const view=document.getElementById('rewind-class-view');
  if(!view)return;
  view.rewind_source_dispose?.();
  view.rewind_type_request?.abort();
  const structure=view.rewind_structure||view;
  const pages=document.getElementById('class-pages'),metadata=document.getElementById('class_source');
  if(pages)structure.before(pages);
  if(metadata)structure.before(metadata);
  structure.remove();view.remove();
  const button=document.querySelector('[data-rewind-source]');
  if(button){button.textContent='Recovered C# · local';button.title='';}
}
function rewind_session_busy(){
  if(!rewind_busy){
    rewind_detach_source();++rewind_generation;
    ++rewind_run;++rewind_cache_generation;
    const methods=rewind_el('methods');if(methods)methods.hidden=true;
  }
  rewind_busy=true;rewind_session_flag(true);rewind_lock_scope(true);
  rewind_el('start').disabled=true;rewind_el('cancel').disabled=false;
  rewind_el('automatic').disabled=true;rewind_el('manual').disabled=true;
}
function rewind_finish_recovery(message,completed=false){
  ++rewind_run;rewind_busy=false;rewind_session_flag(false);rewind_lock_scope(false);
  rewind_el('start').disabled=!rewind_available||!rewind_session_ready;
  rewind_el('cancel').disabled=true;
  rewind_el('automatic').disabled=false;rewind_el('manual').disabled=false;
  rewind_el('recovery-status').textContent=message;
  if(!completed&&rewind_el('methods'))rewind_el('methods').hidden=true;
  if(completed)rewind_progress('Completed',1,1);
  else{rewind_el('progress').value=0;rewind_el('progress-label').textContent='Not running';}
}
function cancel_rewind_recovery(){
  if(!rewind_busy||!rewind_session)return;
  if(!confirm('Cancel recovery? Current analysis progress will be lost.'))return;
  rewind_el('cancel').disabled=true;
  rewind_el('recovery-status').textContent='Cancelling…';
  rewind_session.postMessage({kind:'cancel'});
}
async function rewind_session_message({data}){
  if(data.kind==='unsupported'){
    if(rewind_session_owner&&rewind_session_owner.port===rewind_session){
      rewind_session.close();rewind_session=null;rewind_session_owner=null;rewind_session_ready=false;
      rewind_session_connect(true);
    }else rewind_finish_recovery('Browser does not support background analysis workers.');
    return;
  }
  if(data.kind==='idle'){
    rewind_session_ready=true;
    if(rewind_busy){rewind_session_download=false;rewind_finish_recovery('Previous session is unavailable. Restart recovery.');rewind_check_engine(false);}
    else{rewind_session_flag(false);rewind_check_engine();}
    return;
  }
  if(data.kind==='running'){
    rewind_session_ready=true;rewind_available=true;
    if(!rewind_busy){
      const settings=data.settings||{};
      rewind_set_input_mode(settings.input_mode||'automatic',false);
      for(const [name,value] of [['assembly',settings.assembly],['type-filter',settings.type_filter],['mode',settings.mode],['unity',settings.unity],['workers',settings.workers]])if(value!==undefined&&rewind_el(name))rewind_el(name).value=String(value);
    }
    rewind_session_busy();
    rewind_el('cancel').disabled=!!data.finishing;
    if(data.progress)rewind_session_message({data:data.progress});
    if(!data.persisted)rewind_el('cache-status').textContent=data.storage_checked?'Local session backup unavailable. Keep this browser open.':'Preparing local session backup…';
    else rewind_el('cache-status').textContent='Active analysis saved locally.';
    return;
  }
  if(data.kind==='progress'){
    if(rewind_busy){rewind_el('recovery-status').textContent=data.message;rewind_progress(data.phase||data.message,data.done,data.total);}
    return;
  }
  if(data.kind==='cancelled'||data.kind==='error'){
    rewind_session_ready=true;
    rewind_session_download=false;
    if(data.kind==='error'&&String(data.message).includes('Reuse cache disabled'))rewind_el('reuse').checked=false;
    rewind_finish_recovery(data.kind==='cancelled'?'Recovery cancelled.':'Recovery failed: '+data.message);
    rewind_restore_cache();rewind_check_engine(false);
    return;
  }
  if(data.kind==='completed'){
    rewind_session_ready=true;
    const record=data.record,download=rewind_session_download;
    rewind_session_download=false;
    rewind_finish_recovery(data.reused?'Exact input and recovery settings match saved result. No reanalysis needed.':record?.mode==='dump'?'Exported dump.cs and dummy DLLs. Open the ZIP in your local editor.':'Recovery finished. See recovery-report.tsv for reconstruction gaps.',true);
    if(!record||!(record.blob instanceof Blob))return;
    rewind_detach_source();
    if(download)rewind_download(record.blob);
    const generation=++rewind_cache_generation;
    rewind_cache=record;
    rewind_el('cache-download').disabled=false;
    rewind_el('cache-status').textContent=rewind_cache_text(record,data.saved?'Cached':'Session only; cache failed');
    try{
      const files=await rewind_cached_files(record.blob);
      if(generation!==rewind_cache_generation||rewind_busy)return;
      rewind_files=files;rewind_filter_files();void rewind_method_summary(files,generation);
    }catch(error){if(generation===rewind_cache_generation)rewind_el('recovery-status').textContent='ZIP available; preview unavailable: '+error.message;}
    if(data.saved)rewind_session?.postMessage({kind:'ack',key:record.key,created:record.created});
    rewind_check_engine(false);
  }
}
function rewind_session_connect(dedicated=false){
  if(rewind_session)return;
  try{
    if(!dedicated&&typeof SharedWorker==='function'){
      const owner=new SharedWorker('/rewind/session.js',{name:'bnm_rewind_session',type:'module',extendedLifetime:true});
      rewind_session_owner=owner;
      rewind_session=owner.port;
      owner.onerror=()=>{
        if(rewind_session_owner!==owner)return;
        owner.port.close();rewind_session=null;rewind_session_owner=null;rewind_session_ready=false;
        rewind_session_connect(true);
      };
      rewind_session.start();
    }else{
      const owner=new Worker('/rewind/session.js',{type:'module'});
      rewind_session_owner=rewind_session=owner;
      owner.onerror=event=>{
        if(rewind_session_owner!==owner)return;
        owner.terminate();rewind_session=null;rewind_session_owner=null;rewind_session_ready=false;
        rewind_finish_recovery('Session worker failed: '+(event.message||'unknown error'));
      };
    }
    rewind_session.onmessage=rewind_session_message;
    rewind_session.postMessage({kind:'attach'});
  }catch(error){
    rewind_session=null;rewind_session_owner=null;rewind_session_ready=false;
    if(!dedicated&&typeof SharedWorker==='function')rewind_session_connect(true);
    else rewind_finish_recovery('Session unavailable: '+error.message);
  }
}
function rewind_download(blob){
  const url=URL.createObjectURL(blob),link=document.createElement('a');
  link.href=url;link.download='BNMExplorer-Rewind.zip';document.body.appendChild(link);link.click();link.remove();setTimeout(()=>URL.revokeObjectURL(url),1000);
}
function rewind_cache_request(action,record){
  return new Promise((resolve,reject)=>{
    if(typeof indexedDB==='undefined'){reject(new Error('IndexedDB unavailable'));return;}
    const request=indexedDB.open('bnmexplorer_rewind',1);
    request.onupgradeneeded=()=>request.result.createObjectStore('recovery');
    request.onerror=()=>reject(request.error);
    request.onblocked=()=>reject(new Error('Local cache database is blocked'));
    request.onsuccess=()=>{
      const db=request.result;
      try{
        const tx=db.transaction('recovery',action==='get'?'readonly':'readwrite'),store=tx.objectStore('recovery');
        if(action==='delete')store.delete('runtime_helpers');
        const op=action==='get'?store.get('latest'):action==='put'?store.put(record,'latest'):store.delete('latest');
        tx.oncomplete=()=>{db.close();resolve(op.result);};
        tx.onerror=tx.onabort=()=>{db.close();reject(tx.error||op.error||new Error('Local cache transaction failed'));};
      }catch(error){db.close();reject(error);}
    };
  });
}
function rewind_cache_text(record,prefix='Cached'){
  return prefix+': '+String(record.label||'Previous recovery')+' · '+String(record.assembly||'*')+' · '+String(record.mode||'full')+(record.type_filter?' · filter: '+record.type_filter:'')+' · '+new Date(record.created).toLocaleString()+(prefix==='Cached'?' · cached':'');
}
async function rewind_restore_cache(){
  const generation=++rewind_cache_generation;
  try{
    const record=await rewind_cache_request('get');
    if(generation!==rewind_cache_generation||rewind_busy)return;
    if(!record||!(record.blob instanceof Blob)){rewind_el('cache-status').textContent='No saved recovery.';return;}
    const files=await rewind_cached_files(record.blob);
    if(generation!==rewind_cache_generation||rewind_busy)return;
    rewind_cache=record;rewind_files=files;rewind_filter_files();void rewind_method_summary(files,generation);
    rewind_el('cache-download').disabled=false;
    rewind_el('cache-status').textContent=rewind_cache_text(record);
  }catch(error){if(generation===rewind_cache_generation)rewind_el('cache-status').textContent='Local cache unavailable: '+error.message;}
}
async function rewind_save_cache(record){
  rewind_detach_source();
  const generation=++rewind_cache_generation;
  rewind_cache=record;
  const sources=rewind_el('sources');if(sources)sources.open=true;
  rewind_el('cache-download').disabled=false;
  rewind_el('cache-status').textContent=rewind_cache_text(record,'Saving locally');
  try{
    await rewind_cache_request('put',record);
    if(generation===rewind_cache_generation)rewind_el('cache-status').textContent=rewind_cache_text(record);
  }catch(error){if(generation===rewind_cache_generation)rewind_el('cache-status').textContent=rewind_cache_text(record,'Session only; cache failed ('+error.message+')');}
}
async function rewind_clear_cache(){
  if(rewind_busy)return;
  if(rewind_el('methods'))rewind_el('methods').hidden=true;
  rewind_session?.postMessage({kind:'clear'});
  const generation=++rewind_cache_generation;
  rewind_detach_source();++rewind_generation;
  rewind_cache=null;rewind_files=[];rewind_source_record_request=null;rewind_source_index_request=null;rewind_filter_files();rewind_el('cache-download').disabled=true;
  try{await rewind_cache_request('delete');if(generation===rewind_cache_generation)rewind_el('cache-status').textContent='Local cache cleared.';}
  catch(error){if(generation===rewind_cache_generation)rewind_el('cache-status').textContent='Could not clear local cache: '+error.message;}
}
function rewind_download_cached(){if(rewind_cache)rewind_download(rewind_cache.blob);}
function rewind_zip_path(path){
  return path.length>0&&path.length<=4096&&!/[\\\x00-\x1f\x7f:]/.test(path)&&!path.startsWith('/')&&path.split('/').every(part=>part!=='.'&&part!=='..');
}
async function rewind_zip_view(blob,start,length){
  if(!Number.isSafeInteger(start)||!Number.isSafeInteger(length)||start<0||length<0||start+length>blob.size)throw new Error('Invalid ZIP range');
  return new DataView(await blob.slice(start,start+length).arrayBuffer());
}
const rewind_crc_table=Uint32Array.from({length:256},(_,value)=>{
  for(let i=0;i<8;i++)value=value&1?(value>>>1)^0xedb88320:value>>>1;
  return value;
});
async function rewind_checked_text(blob,entry){
  const bytes=new Uint8Array(await blob.arrayBuffer());
  let crc=0xffffffff;
  for(const byte of bytes)crc=(crc>>>8)^rewind_crc_table[(crc^byte)&255];
  if(((~crc)>>>0)!==entry.crc)throw Error('ZIP checksum mismatch. Recover again with Reuse cache off.');
  return new TextDecoder('utf-8',{fatal:true}).decode(bytes);
}
async function rewind_zip_text(blob,entry){
  if(entry.size>2*1024*1024||entry.packed>4*1024*1024)throw new Error('File exceeds the 2 MiB preview limit. Open it in your local editor.');
  const header=await rewind_zip_view(blob,entry.offset,30);
  if(header.getUint32(0,true)!==0x04034b50||header.getUint16(8,true)!==entry.method||header.getUint16(6,true)&1)throw new Error('Invalid ZIP local header');
  const length=header.getUint16(26,true);
  const local_name=await blob.slice(entry.offset+30,entry.offset+30+length).arrayBuffer();
  if(new TextDecoder('utf-8',{fatal:true}).decode(local_name)!==entry.path)throw Error('ZIP path mismatch');
  const start=entry.offset+30+length+header.getUint16(28,true);
  if(start+entry.packed>entry.directory)throw new Error('Invalid compressed entry range');
  const payload=blob.slice(start,start+entry.packed);
  if(entry.method===0){if(payload.size!==entry.size)throw new Error('ZIP size mismatch');return rewind_checked_text(payload,entry);}
  if(typeof DecompressionStream==='undefined')throw new Error('This browser cannot preview compressed ZIP entries. Extract the ZIP locally.');
  const reader=payload.stream().pipeThrough(new DecompressionStream('deflate-raw')).getReader();
  const chunks=[];let total=0;
  try{
    for(;;){const {done,value}=await reader.read();if(done)break;total+=value.byteLength;if(total>entry.size||total>2*1024*1024)throw new Error('ZIP decompressed size exceeds limit');chunks.push(value);}
  }finally{await reader.cancel().catch(()=>{});reader.releaseLock();}
  if(total!==entry.size)throw new Error('ZIP size mismatch');
  return rewind_checked_text(new Blob(chunks),entry);
}
async function rewind_zip_files(blob){
  if(blob.size<22||blob.size>1024*1024*1024)throw new Error('Unsupported ZIP size');
  const tail_start=Math.max(0,blob.size-65557),tail=await rewind_zip_view(blob,tail_start,blob.size-tail_start);
  let eocd=-1;
  for(let i=tail.byteLength-22;i>=0;i--)if(tail.getUint32(i,true)===0x06054b50&&i+22+tail.getUint16(i+20,true)===tail.byteLength){eocd=i;break;}
  if(eocd<0)throw new Error('ZIP directory missing');
  let count=tail.getUint16(eocd+10,true),directory_end=tail_start+eocd;
  const length=tail.getUint32(eocd+12,true),offset=tail.getUint32(eocd+16,true);
  if(tail.getUint16(eocd+4,true)||tail.getUint16(eocd+6,true)||tail.getUint16(eocd+8,true)!==count)throw new Error('Unsupported ZIP volumes');
  if(count===65535&&directory_end>=76&&offset+length!==directory_end){
    const wide=await rewind_zip_view(blob,directory_end-76,76);
    directory_end-=76;
    if(wide.getUint32(0,true)!==0x06064b50||wide.getUint32(56,true)!==0x07064b50||wide.getBigUint64(64,true)!==BigInt(directory_end)||
      wide.getBigUint64(40,true)!==BigInt(length)||wide.getBigUint64(48,true)!==BigInt(offset)||wide.getBigUint64(24,true)!==wide.getBigUint64(32,true))
      throw new Error('Invalid ZIP64 directory');
    count=Number(wide.getBigUint64(32,true));
  }
  if(count>length/46||length>32*1024*1024||offset+length>directory_end)throw new Error('Unsupported ZIP directory');
  const directory=await rewind_zip_view(blob,offset,length),decoder=new TextDecoder('utf-8',{fatal:true}),files=[],paths=new Set();
  let pos=0;
  for(let i=0;i<count;i++){
    if(pos+46>length||directory.getUint32(pos,true)!==0x02014b50)throw new Error('Invalid ZIP directory entry');
    const crc=directory.getUint32(pos+16,true);
    const flags=directory.getUint16(pos+8,true),method=directory.getUint16(pos+10,true),packed=directory.getUint32(pos+20,true),size=directory.getUint32(pos+24,true);
    const name_length=directory.getUint16(pos+28,true),extra_length=directory.getUint16(pos+30,true),comment_length=directory.getUint16(pos+32,true),local_offset=directory.getUint32(pos+42,true);
    const next=pos+46+name_length+extra_length+comment_length;
    if(next>length||local_offset+30>offset||directory.getUint16(pos+34,true)!==0)throw new Error('Invalid ZIP entry range');
    const path=decoder.decode(new Uint8Array(directory.buffer,directory.byteOffset+pos+46,name_length));
    pos=next;
    if(!rewind_zip_path(path)||paths.has(path))throw new Error('Unsafe or duplicate ZIP path');
    paths.add(path);
    const name=path.split('/').pop();
    if(!/\.cs$/i.test(name)&&!['recovery-report.tsv','recovery-summary.json'].includes(name.toLowerCase()))continue;
    if(flags&1||![0,8].includes(method))continue;
    const entry={size,packed,method,crc,path,offset:local_offset,directory:offset};
    files.push({name,size,webkitRelativePath:path,text:()=>rewind_zip_text(blob,entry)});
  }
  if(pos!==length)throw new Error('ZIP directory length mismatch');
  return files;
}
const rewind_directories=new WeakMap();
function rewind_cached_files(blob){
  let pending=rewind_directories.get(blob);
  if(!pending){
    pending=rewind_zip_files(blob).catch(error=>{rewind_directories.delete(blob);throw error;});
    rewind_directories.set(blob,pending);
  }
  return pending;
}
async function rewind_method_summary(files,generation){
  const element=rewind_el('methods');
  if(!element||rewind_busy)return;
  const summary=files.find(item=>item.webkitRelativePath==='recovery-summary.json');
  if(!summary)return;
  try{
    const meta=JSON.parse(await summary.text());
    if(generation!==rewind_cache_generation||rewind_busy)return;
    if(meta.mode==='dump'){
      element.hidden=false;
      element.textContent='Metadata v'+meta.metadata_version+' · '+meta.assemblies_written+' DLLs · '+meta.type_count+' types · '+meta.method_count+' method declarations';
      return;
    }
    const count=meta.ordinary_methods+meta.generic_shared;
    const emitted=meta.ordinary_gap_free+meta.ordinary_with_gaps+meta.generic_gap_free+meta.generic_with_gaps;
    if(!Number.isSafeInteger(count)||!Number.isSafeInteger(emitted)||emitted>count||emitted<0)return;
    element.hidden=false;
    element.textContent='Processed '+count.toLocaleString()+' methods · '+emitted.toLocaleString()+' bodies written · '+(count-emitted).toLocaleString()+' stubs';
    if(/^[0-9A-F]{64}$/.test(meta.method_set))element.textContent+=' · Set '+meta.method_set.slice(0,12);
  }catch{}
}
async function rewind_import_zip(input){
  const file=input.files[0];if(!file||rewind_busy)return;
  input.value='';
  const generation=++rewind_cache_generation;
  const current=()=>generation===rewind_cache_generation&&!rewind_busy;
  const status=rewind_el('status');
  status.textContent='Checking ZIP…';
  try{
    const files=await rewind_zip_files(file);
    if(!current())return;
    const summary=files.find(item=>item.webkitRelativePath==='recovery-summary.json');
    if(!summary){
      rewind_files=files;rewind_filter_files();status.textContent='Preview only · missing recovery-summary.json';return;
    }
    const meta=JSON.parse(await summary.text());
    if(!current())return;
    const count=files.filter(item=>item.webkitRelativePath.startsWith('src/')&&item.name.endsWith('.cs')).length;
    if(meta.planned_methods!==undefined&&(!Number.isSafeInteger(meta.planned_methods)||meta.planned_methods<0||
       meta.planned_methods!==meta.ordinary_methods+meta.generic_shared||!(/^[0-9A-F]{64}$/.test(meta.method_set))))throw Error('Invalid method summary');
    const valid_sources=meta.mode==='dump'?files.some(f=>f.webkitRelativePath==='dump.cs')&&Number.isSafeInteger(meta.assemblies_written)&&meta.assemblies_written>0:count>0&&count===meta.source_types&&meta.source_expected===count;
    if(!valid_sources||!/^bnm-rewind-full-analysis-\d+$/.test(meta.engine_id)||
      !/^[0-9A-F]{64}$/.test(meta.key)||!['fast','full','turbo','dump'].includes(meta.mode)||typeof meta.assembly!=='string'||typeof meta.type_filter!=='string'||typeof meta.unity!=='string')
      throw Error('Incomplete or incompatible Rewind archive');
    const record={imported:true,blob:new Blob([file],{type:'application/zip'}),label:String(meta.label||file.name),key:meta.key,assembly:meta.assembly,
      unity:meta.unity,type_filter:meta.type_filter,mode:meta.mode,created:Date.now()};
    rewind_el('mode').value=record.mode;rewind_el('type-filter').value=record.type_filter;
    rewind_set_scope(record.assembly);
    rewind_el('reuse').checked=true;rewind_el('filter').value='';
    rewind_files=files;rewind_filter_files();
    status.textContent=meta.mode==='dump'?'Imported dump.cs and dummy DLL archive': 'Imported '+count.toLocaleString()+' sources · '+file.name;
    rewind_source_record_request=null;rewind_source_index_request=null;
    rewind_directories.set(record.blob,Promise.resolve(files));
    if(rewind_el('methods'))rewind_el('methods').hidden=true;
    const saving=rewind_save_cache(record);
    void rewind_method_summary(files,rewind_cache_generation);
    await saving;
  }catch(error){if(current())status.textContent='Could not import ZIP: '+error.message;}
}
async function start_rewind_recovery(){
  if(!rewind_available||rewind_busy)return;
  const status=rewind_el('recovery-status');
  const manual=rewind_input_mode==='manual';
  const apk=manual?rewind_el('apk').files[0]:null,binary=manual?rewind_el('binary').files[0]:null,metadata=manual?rewind_el('metadata').files[0]:null;
  const registered=manual?null:rewind_registered;
  const unity=registered?registered.unity:rewind_el('unity').value.trim(),assembly=rewind_el('assembly').value.trim(),type_filter=rewind_el('type-filter').value.trim(),mode=rewind_el('mode').value;
  if(mode==='dump'&&type_filter){status.textContent='Clear the type filter to export complete assemblies.';return;}
  if(!manual&&!registered){status.textContent=rewind_auto_pending?'Preparing files… Wait for readiness.':'Automatic input unavailable. '+(rewind_reason_text[rewind_auto_reason]||'No package files.')+' Try Manual.';return;}
  if(!assembly||(!registered&&!apk&&(!binary||!metadata))||(apk&&(binary||metadata))){status.textContent='Select one APK or matching pair, and enter an assembly (* for all).';return;}
  if((apk&&apk.size>1024*1024*1024)||(binary&&binary.size>256*1024*1024)||(metadata&&metadata.size>64*1024*1024)){status.textContent='Browser limits: 1 GiB APK, 256 MiB native binary, 64 MiB metadata.';return;}
  if(!rewind_session_ready||!rewind_session){status.textContent='Connecting to local recovery session…';rewind_session_connect();return;}
  rewind_session_busy();rewind_session_download=true;status.textContent='Opening files locally…';rewind_progress('Preparing input');
  try{
    const same_input=registered?rewind_cache?.input_generation===registered.generation:!rewind_cache?.input_generation;
    const known_key=same_input&&!rewind_cache?.imported&&rewind_el('reuse').checked&&rewind_cache?.blob instanceof Blob?rewind_cache.key||'':'';
    const workers=Number(rewind_el('workers')?.value)||0;
    const input={...(registered?{registered:registered.generation}:apk?{apk}:{binary,metadata}),unity,assembly,typeFilter:type_filter,mode,workers,knownKey:known_key};
    const settings={unity,assembly,type_filter,mode,workers,input_generation:registered?.generation||'',input_mode:rewind_input_mode,label:registered?'Running app':apk?apk.name||'APK':binary.name||'Binary'};
    rewind_session.postMessage({kind:'start',input,settings});
  }catch(error){rewind_session_download=false;rewind_finish_recovery('Recovery failed: '+error.message);}

}
async function rewind_pair(local){
  const button=rewind_el('pair'),output=rewind_el('pair-result');
  const code=local?'':await ask_value('Connect over Wi-Fi','Enter the eight-character code shown on the device.');
  if(!local&&!code)return;
  button.disabled=true;
  try{
    const response=await fetch('/rewind/pair',{method:'POST',headers:{'X-BNM-Rewind-Input':'pair'},body:code.trim(),redirect:'error',cache:'no-store'});
    if(!response.ok)throw Error();
    output.textContent=local?(await response.text())+' · 2 min · Trusted Wi-Fi only (HTTP)':'Paired · 15 min';
    if(!local)rewind_check_engine();
  }catch{output.textContent=local?'Code unavailable':'Pairing failed. Request a new code.';}
  finally{button.disabled=false;}
}
function open_metadata_dump(scope='*'){
  document.getElementById('ue_menu')?.close();
  open_rewind_dump();
  if(rewind_busy)return;
  rewind_el('mode').value='dump';
  rewind_el('type-filter').value='';
  rewind_set_scope(scope);
  rewind_set_input_mode('manual');
}
function open_rewind_dump(){
  const panel=rewind_el('panel');
  if(panel.open)return;
  const local=['localhost','127.0.0.1','[::1]'].includes(globalThis.location?.hostname);
  const pair=rewind_el('pair');
  if(pair){
    pair.textContent=local?'Wi-Fi code':'Pair device';
    pair.onclick=()=>rewind_pair(local);
  }
  if(typeof panel.showModal==='function')panel.showModal();else panel.setAttribute('open','');
  rewind_set_input_mode(rewind_input_mode,false);rewind_session_connect();if(rewind_session_ready&&!rewind_busy)rewind_check_engine();if(!rewind_busy&&!rewind_cache&&!rewind_files.length)rewind_restore_cache();
}
function rewind_source_path(asm,ns,cls){
  return 'src/'+asm.replace(/\.dll$/i,'')+'/'+(ns?ns.replace(/\./g,'/')+'/':'')+cls+'.cs';
}
function rewind_source_index(files){
  const simple=new Map(),full=new Map(),paths=new Set();
  for(const file of files){
    const path=file.webkitRelativePath||'',parts=path.split('/');
    if(parts.length<3||parts[0]!=='src'||!path.endsWith('.cs'))continue;
    paths.add(path);
    const name=parts.pop().slice(0,-3),asm=parts[1]+'.dll',ns=parts.slice(2).join('.');
    if(!/^[_A-Za-z][\w]*(?:`[0-9]+)?$/.test(name))continue;
    const display=name.replace(/`[0-9]+$/,''),qualified=(ns?ns+'.':'')+display;
    const entry={a:asm,ns,name,display,path};
    for(const [map,key] of [[simple,display],[full,qualified]]){
      if(!map.has(key))map.set(key,[]);
      map.get(key).push(entry);
    }
  }
  return {simple,full,paths};
}
let rewind_source_record_request=null,rewind_source_index_request=null;
async function rewind_source_cached(generation){
  if(rewind_busy)return null;
  let record=rewind_cache;
  if(!record){
    if(!rewind_source_record_request||rewind_source_record_request.generation!==generation){
      const promise=rewind_cache_request('get');
      rewind_source_record_request={generation,promise};
    }
    record=await rewind_source_record_request.promise;
    if(generation!==rewind_cache_generation)return null;
    if(record?.blob instanceof Blob)rewind_cache=record;
  }
  if(!(record?.blob instanceof Blob)||generation!==rewind_cache_generation)return null;
  if(!rewind_source_index_request||rewind_source_index_request.blob!==record.blob){
    const promise=rewind_cached_files(record.blob).then(files=>({files,index:rewind_source_index(files),by_path:new Map(files.map(file=>[file.webkitRelativePath,file]))}));
    rewind_source_index_request={blob:record.blob,promise};
  }
  const result=await rewind_source_index_request.promise;
  return generation===rewind_cache_generation&&rewind_cache?.blob===record.blob?{record,...result}:null;
}
function rewind_source_lower_bound(array,value){
  let first=0,last=array.length;
  while(first<last){const mid=first+Math.floor((last-first)/2);if(array[mid]<value)first=mid+1;else last=mid;}
  return first;
}
function rewind_source_column(code,column){
  if(code===9)return column+4-column%4;
  if(code===10||code===13||code>=0x300&&code<=0x36f)return column;
  return column+((code>=0x1100&&code<=0x115f)||(code>=0x2e80&&code<=0xa4cf)||(code>=0xac00&&code<=0xd7a3)||(code>=0xf900&&code<=0xfaff)||(code>=0xff01&&code<=0xff60)?2:1);
}
function rewind_source_model(text){
  let count=1;for(let i=0;i<text.length;++i)if(text.charCodeAt(i)===10)++count;
  const starts=new Uint32Array(count+1),columns=new Uint32Array(count),long_lines=new Map();let line=0,column=0,max_columns=0;
  for(let i=0;i<=text.length;++i){
    const code=text.charCodeAt(i);
    if(i===text.length||code===10){
      columns[line]=column;max_columns=Math.max(max_columns,column);
      if(column>4096){
        const checkpoints=[0];let width=0;
        for(let j=starts[line];j<i;++j){if(j>starts[line]&&(j-starts[line])%256===0)checkpoints.push(width);width=rewind_source_column(text.charCodeAt(j),width);}
        long_lines.set(line,checkpoints);
      }
      starts[++line]=Math.min(i+1,text.length);column=0;
    }else column=rewind_source_column(code,column);
  }
  const literal_starts=[],literal_ends=[],literal_kinds=[];
  rewind_source_literals(text,0,text.length,(from,to,kind)=>{literal_starts.push(from);literal_ends.push(to);literal_kinds.push(kind);});
  return {text,starts,columns,long_lines,max_columns,literal_starts,literal_ends,literal_kinds,count};
}
function rewind_source_slice(model,line,left,right){
  const start=model.starts[line],end=model.starts[line+1],checkpoints=model.long_lines.get(line);
  if(!checkpoints)return {from:start,to:end,column:0};
  const low=Math.max(0,Math.floor(left)-64),high=Math.ceil(right)+64;
  let point=Math.max(0,rewind_source_lower_bound(checkpoints,low)-2),at=start+point*256,column=checkpoints[point],from=at,base=column;
  while(at<end&&column<=low){
    if(column%4===0&&!(model.text.charCodeAt(at)>=0xdc00&&model.text.charCodeAt(at)<=0xdfff)){from=at;base=column;}
    column=rewind_source_column(model.text.charCodeAt(at++),column);
  }
  at=from;column=base;while(at<end&&column<=high)column=rewind_source_column(model.text.charCodeAt(at++),column);
  if(at<end&&model.text.charCodeAt(at)>=0xdc00&&model.text.charCodeAt(at)<=0xdfff)++at;
  return {from,to:at,column:base};
}
function rewind_source_hit_column(model,line,offset){
  const start=model.starts[line],points=model.long_lines.get(line),point=points?Math.floor((offset-start)/256):0;
  let at=start+point*256,column=points?points[Math.min(point,points.length-1)]:0;
  while(at<offset)column=rewind_source_column(model.text.charCodeAt(at++),column);
  return column;
}
function rewind_source_literals(text,start,end,found){
  const pattern=/\/\/|\/\*|\$+@?"|@\$?"|"|'/g;
  pattern.lastIndex=start;
  while(pattern.lastIndex<end){
    const match=pattern.exec(text);if(!match||match.index>=end)break;
    const first=match.index,value=match[0];
    if(!value){pattern.lastIndex=first+1;continue;}
    let to=pattern.lastIndex,kind='c-st';
    if(value==='//'){const next=text.indexOf('\n',to);to=next<0?text.length:next;kind='c-cm';}
    else if(value==='/*'){const next=text.indexOf('*/',to);to=next<0?text.length:next+2;kind='c-cm';}
    else{
      const quote=value[value.length-1],verbatim=value.includes('@');
      let count=1;
      if(!verbatim&&quote==='"'){while(text[to]==='"'){++to;++count;}}
      if(count>=3){const next=text.indexOf('"'.repeat(count),to);to=next<0?text.length:next+count;}
      else if(count===1){
        while(to<text.length){
          const ch=text[to++];
          if(verbatim&&ch==='"'&&text[to]==='"'){++to;continue;}
          if(!verbatim&&ch==='\\'){if(to<text.length)++to;continue;}
          if(ch===quote||(!verbatim&&(ch==='\n'||ch==='\r')))break;
        }
      }
    }
    to=Math.max(to,first+1);found(first,to,kind);pattern.lastIndex=to;
  }
}
const rewind_source_keywords=new Set('abstract as base bool break byte case catch char checked class const continue decimal default delegate do double else enum event explicit extern false finally fixed float for foreach goto if implicit in int interface internal is lock long namespace new null object operator out override params private protected public readonly ref return sbyte sealed short sizeof stackalloc static string struct switch this throw true try typeof uint ulong unchecked unsafe ushort using virtual void volatile while add alias and ascending async await by descending dynamic equals from get global group init into join let managed nameof nint not notnull nuint on or orderby partial record remove required scoped select set unmanaged value var when where with yield'.split(' '));
function rewind_source_reference(word,index){
  const parts=word.split('.');
  for(let n=parts.length;n>1;--n){
    const prefix=parts.slice(0,n).join('.');
    if(index.full.has(prefix))return prefix;
  }
  if(index.simple.has(parts[0])||/^[A-Z][_A-Za-z0-9]*$/.test(parts[0]))return parts[0];
  return '';
}
function rewind_source_render(row,model,range,index,on_reference,budget,search){
  const text=model.text,out=document.createDocumentFragment();let pending_text='',position=range.from;
  let hit=search.length?rewind_source_lower_bound(search.hits,range.from-search.length+1):0;
  const flush=()=>{if(pending_text){out.append(pending_text);pending_text='';}};
  const append=(value,kind,reference)=>{
    if(!value)return;const start=position,end=start+value.length;position=end;
    const active=search.length&&hit<search.hits.length&&search.hits[hit]<end;
    if((!kind||budget.spans<=0)&&!active){pending_text+=value;return;}
    flush();let parent=out;
    if(kind&&budget.spans>0){
      --budget.spans;parent=document.createElement(reference?'a':'span');parent.className=kind;
      if(reference){parent.href='#';parent.title='Open exact type '+reference+' in Assemblies';parent.onclick=event=>{event.preventDefault();on_reference(reference);};}
      out.append(parent);
    }
    let at=start;
    while(search.length&&hit<search.hits.length&&search.hits[hit]<end){
      const from=Math.max(start,search.hits[hit]),to=Math.min(end,search.hits[hit]+search.length);
      if(to>from&&(budget.marks>0||hit===search.selected)){
        parent.append(value.slice(at-start,from-start));const mark=document.createElement('mark');mark.textContent=value.slice(from-start,to-start);
        if(hit===search.selected)mark.className='rewind-current-hit';else --budget.marks;
        parent.append(mark);at=to;
      }
      if(search.hits[hit]+search.length>end)break;++hit;
    }
    parent.append(value.slice(at-start));
  };
  const plain=(from,to)=>{
    const part=text.slice(from,to),pattern=/\b(?:0[xX][\da-fA-F_]+|0[bB][01_]+|\d[\d_]*(?:\.\d[\d_]*)?(?:[eE][+-]?\d[\d_]*)?)[fFdDmMuUlL]*\b|\b[_A-Za-z][\w]*(?:\.[_A-Za-z][\w]*)*/g;
    let offset=0,match;
    while(budget.spans>0&&(match=pattern.exec(part))){
      append(part.slice(offset,match.index));const word=match[0];offset=pattern.lastIndex;
      if((from+match.index===range.from&&range.from>0&&/[\w.]/.test(text[range.from-1]))||(from+offset===range.to&&/[\w.]/.test(text[range.to]||''))){append(word);continue;}
      if(/^\d/.test(word)){append(word,'c-nm');continue;}
      if(rewind_source_keywords.has(word)){append(word,'c-kw');continue;}
      const reference=rewind_source_reference(word,index);
      if(reference){append(reference,'c-ty',reference);append(word.slice(reference.length));}
      else if(/^\s*\(/.test(part.slice(offset,offset+24)))append(word,'c-mt');else append(word);
    }
    append(part.slice(offset));
  };
  let at=range.from,literal=rewind_source_lower_bound(model.literal_ends,at+1);
  while(literal<model.literal_starts.length&&model.literal_starts[literal]<range.to){
    const from=Math.max(at,model.literal_starts[literal]),to=Math.min(range.to,model.literal_ends[literal]);
    plain(at,from);append(text.slice(from,to),model.literal_kinds[literal]);at=to;++literal;
  }
  plain(at,range.to);flush();row.append(out);
}
function rewind_source_viewport(pre,model,index,on_reference,input,prev,next,counter){
  const surface=document.createElement('span');surface.className='rewind-source-surface';pre.append(surface);
  const canvas=document.createElement('canvas'),ctx=canvas.getContext('2d');
  const search={hits:[],length:0,selected:-1};let line_height=21.45,cell=7.8,logical_height=0,logical_width=0,frame=0,search_timer=0,disposed=false,last_key='';
  const logical_scroll=(physical,logical_size,physical_size,view)=>physical*Math.max(0,logical_size-view)/Math.max(1,physical_size-view);
  const physical_scroll=(logical,logical_size,physical_size,view)=>logical*Math.max(0,physical_size-view)/Math.max(1,logical_size-view);
  const dimensions=()=>{
    const style=getComputedStyle(pre);line_height=parseFloat(style.lineHeight)||parseFloat(style.fontSize)*1.65||21.45;
    if(ctx){ctx.font=style.font||'13px monospace';cell=ctx.measureText('0000000000').width/10||7.8;}
    logical_height=model.count*line_height;logical_width=model.max_columns*cell+16;
    surface.style.height=Math.min(24000000,logical_height)+'px';surface.style.width=Math.max(1,Math.min(24000000,logical_width))+'px';last_key='';
  };
  const scroll_state=()=>{
    const height=pre.clientHeight||Math.min(logical_height,720),width=pre.clientWidth||800;
    const physical_height=Math.min(24000000,logical_height),physical_width=Math.min(24000000,logical_width);
    const top=logical_scroll(pre.scrollTop,logical_height,physical_height,height),left=logical_scroll(pre.scrollLeft,logical_width,physical_width,width);
    return {height,width,physical_height,physical_width,top,left};
  };
  const render=()=>{
    frame=0;if(disposed||!pre.isConnected)return;
    const view=scroll_state(),first=Math.max(0,Math.floor(view.top/line_height)-8),last=Math.min(model.count,Math.ceil((view.top+view.height)/line_height)+8);
    const key=[first,last,pre.scrollTop-view.top,pre.scrollLeft-view.left,model.long_lines.size?Math.floor(view.left/cell):0,view.width,search.selected,search.length].join(':');
    if(key===last_key)return;last_key=key;
    const fragment=document.createDocumentFragment(),budget={spans:1800,marks:500};
    for(let line=first;line<last;++line){
      const range=rewind_source_slice(model,line,view.left/cell,(view.left+view.width)/cell),row=document.createElement('span');row.className='rewind-source-row';row.dataset.line=String(line+1);
      row.style.top=(line*line_height+pre.scrollTop-view.top)+'px';row.style.left=(8+range.column*cell+pre.scrollLeft-view.left)+'px';row.style.height=line_height+'px';
      rewind_source_render(row,model,range,index,on_reference,budget,search);fragment.append(row);
    }
    surface.replaceChildren(fragment);
  };
  const schedule=()=>{if(!disposed&&!frame)frame=requestAnimationFrame(render);};
  const jump=()=>{
    if(search.selected<0)return;
    const offset=search.hits[search.selected],line=Math.max(0,rewind_source_lower_bound(model.starts,offset+1)-1),view=scroll_state();
    const top=Math.max(0,Math.min(logical_height-view.height,line*line_height-view.height/3));
    pre.scrollTop=physical_scroll(top,logical_height,view.physical_height,view.height);
    const x=rewind_source_hit_column(model,line,offset)*cell+8;
    if(x<view.left||x+cell*search.length>view.left+view.width){const left=Math.max(0,Math.min(logical_width-view.width,x-view.width/3));pre.scrollLeft=physical_scroll(left,logical_width,view.physical_width,view.width);}
    last_key='';schedule();
  };
  const status=()=>{const count=search.hits.length;prev.disabled=next.disabled=!count;counter.textContent=count?(search.selected+1)+' of '+count+' matches':input.value?'No matches':'';};
  const find=()=>{
    clearTimeout(search_timer);search_timer=0;search.hits=[];search.length=0;search.selected=-1;
    const query=input.value;if(query){
      const expression=new RegExp(query.replace(/[.*+?^${}()|[\]\\]/g,'\\$&'),'gi');let found;
      while((found=expression.exec(model.text)))search.hits.push(found.index);
      search.length=query.length;
      if(search.hits.length){const line=Math.min(model.count-1,Math.floor(scroll_state().top/line_height));search.selected=rewind_source_lower_bound(search.hits,model.starts[line]);if(search.selected>=search.hits.length)search.selected=0;}
    }
    status();last_key='';if(search.selected>=0)jump();else schedule();
  };
  const step=direction=>{if(search_timer){find();return;}if(!search.hits.length)return;search.selected=(search.selected+direction+search.hits.length)%search.hits.length;status();jump();};
  input.oninput=()=>{clearTimeout(search_timer);search_timer=setTimeout(find,120);};
  input.onkeydown=event=>{if(event.key==='Enter'){event.preventDefault();step(event.shiftKey?-1:1);}else if(event.key==='Escape'){input.value='';find();}};
  prev.onclick=()=>step(-1);next.onclick=()=>step(1);prev.disabled=next.disabled=true;
  pre.addEventListener('scroll',schedule,{passive:true});
  const observer=typeof ResizeObserver==='function'?new ResizeObserver(()=>{dimensions();schedule();}):null;
  dimensions();render();if(observer)observer.observe(pre);else window.addEventListener('resize',schedule);
  return ()=>{disposed=true;clearTimeout(search_timer);if(frame)cancelAnimationFrame(frame);if(observer)observer.disconnect();else window.removeEventListener('resize',schedule);pre.removeEventListener('scroll',schedule);};
}
async function rewind_source_resolve(reference,index,signal){
  const qualified=reference.includes('.'),cached=(qualified?index.full:index.simple).get(reference)||[];
  const exact=new Map(),seen=new Set();let cursor='0';
  for(let page=0;cursor&&page<100;++page){
    if(seen.has(cursor))throw Error('Type index is incomplete. Retry.');seen.add(cursor);
    const params=new URLSearchParams({q:reference,limit:'500',cursor});
    const response=await fetch('/api/allclasses?'+params,{signal,cache:'no-store'});
    const data=await response.json();
    if(response.ok===false||!Array.isArray(data.items)||data.indexing===true)throw Error('Type index is unavailable or still loading. Retry.');
    for(const item of data.items){
      if(typeof item.a!=='string'||typeof item.name!=='string'||typeof item.ns!=='string')continue;
      const short=item.name.replace(/`[0-9]+$/,''),full=(item.ns?item.ns+'.':'')+short;
      if((qualified?full:short)!==reference)continue;
      exact.set(JSON.stringify([item.a,item.ns,item.name]),item);
    }
    cursor=data.next_cursor==null?'':String(data.next_cursor);
  }
  if(cursor)throw Error('Type index limit reached; use an exact namespace in Assemblies search.');
  return [...exact.values()].map(item=>({...item,cached:cached.some(c=>rewind_source_path(item.a,item.ns,item.name)===c.path)}));
}
async function rewind_source_navigate(section,reference,index,note,choices){
  if(section.rewind_type_request)section.rewind_type_request.abort();
  const controller=new AbortController();section.rewind_type_request=controller;
  const current=()=>section.isConnected&&section.rewind_type_request===controller;
  note.textContent='Resolving exact type '+reference+'…';choices.replaceChildren();
  try{
    const matches=await rewind_source_resolve(reference,index,controller.signal);if(!current())return;
    if(!matches.length){note.textContent='No exact live type matches '+reference+'.';return;}
    const open=async item=>{
      if(!current())return;
      await load_cls(null,item.a,item.ns,item.name,true);
    };
    if(matches.length===1){await open(matches[0]);return;}
    note.textContent='Multiple exact types named '+reference+'; choose the namespace and assembly.';
    for(const item of matches.slice(0,100)){
      const button=document.createElement('button');button.className='btn';button.textContent=(item.ns?item.ns+'.':'')+item.name+' · '+item.a;button.onclick=()=>open(item);choices.append(button);
    }
    if(matches.length>100)note.textContent+=' Showing 100 of '+matches.length+' matches.';
  }catch(error){if(current())note.textContent=error.message;}
}
function rewind_open_class_sources(){
  const path=rewind_source_path(cur_asm,cur_ns,cur_cls);
  open_rewind_dump();rewind_el('sources').open=true;rewind_el('filter').value=path;rewind_filter_files();
}
async function rewind_current_source(record){
  if(record.imported||record.input_mode!=='automatic'||!record.input_generation)return false;
  const controller=new AbortController();
  const timer=setTimeout(()=>controller.abort(),3000);
  try{
    const reply=await fetch('/rewind/status',{cache:'no-store',headers:{'X-BNM-Rewind-Input':'status'},signal:controller.signal});
    if(!reply.ok)return false;
    const status=await reply.json();
    return status.enabled===true&&status.auto_input===true&&status.generation===record.input_generation;
  }catch{return false;}
  finally{clearTimeout(timer);}
}
function rewind_identifier_warning(text,live=''){
  const unusual=/[\u0100-\u017f]{12,}/g;
  const names=new Set(live.match(unusual)||[]);
  const distinct=new Set();
  for(const match of text.matchAll(unusual)){
    if(!names.has(match[0]))distinct.add(match[0]);
    if(distinct.size>=3)return 'Unusual identifiers in recovered source. Compare with live metadata and verify the input build.';
  }
  return '';
}
async function rewind_show_class_inline(button,automatic=false){
  const asm=cur_asm,ns=cur_ns,cls=cur_cls,panel=document.getElementById('pnl-code'),metadata=panel.querySelector('#class_source'),pages=panel.querySelector('#class-pages');
  const generation=rewind_cache_generation;
  const current=()=>button.isConnected&&cur_asm===asm&&cur_ns===ns&&cur_cls===cls&&generation===rewind_cache_generation;
  button.title='';
  const previous=panel.querySelector('#rewind-class-view');
  if(previous){if(!automatic){rewind_detach_source();button.textContent='Recovered C# · local';}return;}
  let fallback_label='Recovered C# · local';
  button.disabled=true;button.textContent='Reading cached source…';
  try{
    const cached=await rewind_source_cached(generation);if(!current())return;
    if(!metadata||!cached){if(!automatic)rewind_open_class_sources();return;}
    const {record,index,by_path}=cached,expected=rewind_source_path(asm,ns,cls),file=by_path.get(expected);
    if(!file||file.size>2*1024*1024){if(!automatic)rewind_open_class_sources();else{fallback_label=file?'Recovered C# · preview limit':'Recovered C# · not cached';button.title=file?'Source exceeds the safe 2 MiB preview limit. Download the ZIP.':'No recovered source for this exact assembly, namespace and class in the saved analysis.';}return;}
    const verified=await rewind_current_source(record);
    if(!current())return;
    const origin=verified?'':'Saved source is unverified for this app session. Recover from the running app to verify.';
    if(automatic&&!verified){fallback_label='Recovered C# · unverified';button.title=origin;return;}
    const text=await file.text();if(!current())return;
    const warning=rewind_identifier_warning(text,metadata.textContent);
    if(automatic&&warning){fallback_label='Recovered C# · check names';button.title=warning;return;}
    const section=document.createElement('section');section.id='rewind-class-view';
    const note=document.createElement('p');note.className='ws-hint';note.textContent=[rewind_cache_text(record,'Recovered local C#'),origin,warning].filter(Boolean).join(' · ');
    const tools=document.createElement('div');tools.className='rewind-source-tools';
    const find=document.createElement('input'),prev=document.createElement('button'),next=document.createElement('button'),copy=document.createElement('button'),counter=document.createElement('span');
    find.type='search';find.className='inp';find.placeholder='Find in C#';find.setAttribute('aria-label','Find in recovered C#');find.maxLength=512;
    prev.className=next.className=copy.className='btn';prev.textContent='Previous match';next.textContent='Next match';copy.textContent='Copy full C#';counter.setAttribute('role','status');
    const pre=document.createElement('pre');pre.className='rewind-source-code';pre.setAttribute('aria-label','Recovered C# source');pre.tabIndex=0;pre.style.cssText='max-height:70vh;overflow:auto;position:relative;white-space:pre;font:13px/1.65 Consolas,monospace;';
    const navigation=document.createElement('p');navigation.className='rewind-source-note';navigation.setAttribute('role','status');navigation.textContent='Select an underlined identifier to resolve its exact type.';
    const choices=document.createElement('div');choices.className='rewind-source-choices';
    const structure=document.createElement('details');structure.className='rewind-source-structure';const summary=document.createElement('summary');summary.textContent='Generate Structure · live metadata';structure.append(summary);
    copy.onclick=async()=>{try{await navigator.clipboard.writeText(text);copy.textContent='Copied full C#';}catch{const url=URL.createObjectURL(new Blob([text],{type:'text/plain;charset=utf-8'}));const link=document.createElement('a');link.href=url;link.download=file.name;link.click();setTimeout(()=>URL.revokeObjectURL(url),1000);}};
    tools.append(find,prev,next,counter,copy);section.append(note,tools,navigation,choices,pre);section.rewind_structure=structure;metadata.before(section,structure);if(pages)structure.append(pages);structure.append(metadata);
    section.rewind_source_dispose=rewind_source_viewport(pre,rewind_source_model(text),index,reference=>rewind_source_navigate(section,reference,index,navigation,choices),find,prev,next,counter);button.textContent='Show metadata';
  }catch(error){if(current()){fallback_label='Recovered C# · preview failed';button.title=error.message;if(!automatic)rewind_open_class_sources();}}
  finally{if(button.isConnected&&cur_asm===asm&&cur_ns===ns&&cur_cls===cls){button.disabled=false;if(!panel.querySelector('#rewind-class-view'))button.textContent=fallback_label;}}
}
function close_rewind_dump(){
  const panel=rewind_el('panel');
  if(!rewind_busy)++rewind_run;
  rewind_auto_pending=false;++rewind_generation;
  if(typeof panel.close==='function')panel.close();else panel.removeAttribute('open');
}
function rewind_load_files(input){
  ++rewind_generation;++rewind_cache_generation;
  rewind_files=Array.from(input.files||[]).filter(file=>/\.cs$/i.test(file.name)||['recovery-report.tsv','recovery-summary.json'].includes(file.name.toLowerCase()));
  rewind_filter_files();
}
const rewind_search_paths=new WeakMap();
function rewind_filter_files(){
  ++rewind_generation;
  const sources=rewind_el('sources');
  if(sources&&rewind_files.length)sources.open=true;
  const select=rewind_el('files');select.replaceChildren();
  rewind_el('preview').value='';
  const filter=rewind_el('filter').value.trim().toLowerCase();
  let matches=0;
  for(let i=0;i<rewind_files.length;i++){
    const file=rewind_files[i],path=file.webkitRelativePath||file.name;
    if(filter){
      let lower=rewind_search_paths.get(file);
      if(lower===undefined){lower=path.toLowerCase();rewind_search_paths.set(file,lower);}
      if(!lower.includes(filter))continue;
    }
    if(++matches>1000)continue;
    const option=document.createElement('option');option.value=String(i);option.textContent=path;select.appendChild(option);
  }
  select.selectedIndex=-1;
  rewind_el('status').textContent=matches?Math.min(matches,1000)+' / '+matches+' matches'+(matches>1000?' — narrow the filter.':''):'No matching files.';
}
async function rewind_open_selected(){
  const generation=++rewind_generation;
  const select=rewind_el('files'),status=rewind_el('status'),preview=rewind_el('preview');
  const file=select.selectedIndex>=0?rewind_files[Number(select.value)]:null;
  preview.value='';if(!file)return;
  if(file.size>2*1024*1024){status.textContent='File exceeds the 2 MiB preview limit. Open it in your local editor.';return;}
  status.textContent='Reading '+file.name+'…';
  try{const source=await file.text();if(generation!==rewind_generation)return;preview.value=source;status.textContent=(file.webkitRelativePath||file.name)+' · '+file.size.toLocaleString()+' bytes · reconstructed/local only '+rewind_identifier_warning(source);}
  catch(error){if(generation===rewind_generation)status.textContent='Could not read file: '+error.message;}
}

function assembly_export_prompt(message,can_resume){
  return new Promise(resolve=>{
    const panel=document.createElement('dialog');
    panel.className='view_box';
    panel.style.cssText='max-width:min(460px,94vw);height:auto;padding:16px';
    const title=document.createElement('strong'),detail=document.createElement('p'),actions=document.createElement('div');
    title.textContent=can_resume?'Assembly export paused':'Assembly export unavailable';
    detail.textContent=message;
    actions.style.cssText='display:flex;flex-wrap:wrap;gap:8px';
    const add=(name,value)=>{
      const button=document.createElement('button');
      button.className=value==='cancel'?'btn':'btn btn-org';
      button.textContent=name;
      button.onclick=()=>panel.close(value);
      actions.append(button);
    };
    add(can_resume?'Re-enable and retry':'Retry','retry');
    add('Offline C# + DLLs','offline');
    add('Cancel','cancel');
    panel.append(title,detail,actions);
    panel.onclose=()=>{panel.remove();resolve(panel.returnValue);};
    document.body.append(panel);
    panel.showModal();
  });
}

async function assembly_download(endpoint,filename,scope='*'){
  for(;;){
    try{
      const response=await fetch(endpoint,{cache:'no-store'});
      if(response.ok){
        const blob=await response.blob();
        if(!blob.size)throw Error('The server returned an empty export.');
        const url=URL.createObjectURL(blob);
        const link=document.createElement('a');
        link.href=url;link.download=filename;
        document.body.append(link);link.click();link.remove();
        setTimeout(()=>URL.revokeObjectURL(url),1000);
        return true;
      }
      const text=await response.text();
      let info={};
      try{info=JSON.parse(text);}catch{}
      const paused=response.status===409&&info.feature==='assembly'&&info.can_resume===true;
      const action=await assembly_export_prompt(info.error||text||'HTTP '+response.status,paused);
      if(action==='offline'){open_metadata_dump(scope);return true;}
      if(action!=='retry')return false;
      if(paused){
        const resume=await fetch('/api/recovery?feature=assembly',{method:'POST'});
        if(!resume.ok){
          const failure=await resume.json().catch(()=>({}));
          throw Error(failure.error||'Cannot re-enable assembly exports.');
        }
        document.querySelector('[data-recovery-feature="assembly"]')?.remove();
      }
    }catch(error){notice('Export failed. '+error.message);return false;}
  }
}
async function download_dump(){
  const advanced=!!document.getElementById('dump-advanced')?.checked;
  return assembly_download(advanced?'/api/dump?advanced=1':'/api/dump','dump.cs');
}

async function download_dummy_dlls(){
  let response;
  try{response=await fetch('/api/dump/assemblies');}catch(e){notice('Cannot read loaded assemblies: '+e.message);return;}
  if(!response.ok){notice('Cannot read loaded assemblies');return;}
  let assemblies;
  try{assemblies=await response.json();}catch(e){notice('Invalid assembly list');return;}
  if(!Array.isArray(assemblies)||!assemblies.length){notice('No live assemblies. Try Offline C# + DLLs from the Windows menu.');return;}
  const overlay=document.createElement('div');
  Object.assign(overlay.style,{position:'fixed',inset:'0',zIndex:'10000',background:'rgba(0,0,0,.72)',display:'flex',alignItems:'center',justifyContent:'center',padding:'12px'});
  const panel=document.createElement('div');
  Object.assign(panel.style,{width:'min(620px,100%)',maxHeight:'88vh',display:'flex',flexDirection:'column',background:'var(--bg2)',color:'var(--fg)',border:'1px solid var(--brd)',borderRadius:'var(--rad-md)',boxShadow:'0 16px 48px rgba(0,0,0,.55)',overflow:'hidden'});
  const header=document.createElement('div');
  Object.assign(header.style,{display:'flex',alignItems:'center',gap:'10px',padding:'12px',borderBottom:'1px solid var(--brd)'});
  const heading=document.createElement('div');
  heading.textContent='DummyDll assemblies';
  heading.style.cssText='font-size:13px;font-weight:700;flex:1';
  const close=document.createElement('button');
  close.className='btn btn-ic';close.textContent='×';close.onclick=()=>overlay.remove();
  header.append(heading,close);
  const note=document.createElement('div');
  note.textContent='Choose DLLS.';
  note.style.cssText='padding:8px 12px;color:var(--fg-dim);font-size:12px;border-bottom:1px solid var(--brd)';
  const advancedRow=document.createElement('label');
  advancedRow.style.cssText='display:flex;align-items:flex-start;gap:8px;padding:9px 12px;border-bottom:1px solid var(--brd);cursor:pointer';
  const advancedCheck=document.createElement('input');
  advancedCheck.type='checkbox';
  advancedCheck.checked=!!document.getElementById('dump-advanced')?.checked;
  advancedCheck.style.cssText='margin:2px 0 0;accent-color:var(--org)';
  const advancedText=document.createElement('span');
  advancedText.style.cssText='display:flex;flex-direction:column;gap:3px';
  const advancedTitle=document.createElement('strong');
  advancedTitle.textContent='Advanced Dump';
  advancedTitle.style.cssText='font-size:12px;color:var(--fg)';
  const advancedHint=document.createElement('span');
  advancedHint.textContent='Experimental. Some field defaults may be missing.';
  advancedHint.style.cssText='font-size:12px;line-height:1.4;color:var(--fg-dim)';
  advancedText.append(advancedTitle,advancedHint);
  advancedRow.append(advancedCheck,advancedText);
  const tools=document.createElement('div');
  tools.style.cssText='display:flex;gap:6px;align-items:center;padding:8px 12px;border-bottom:1px solid var(--brd);flex-wrap:wrap';
  const search=document.createElement('input');
  search.className='inp';search.placeholder='Filter assemblies...';search.style.cssText='flex:1;min-width:150px';
  const recommended=document.createElement('button');recommended.className='btn';recommended.textContent='Recommended';
  const all=document.createElement('button');all.className='btn';all.textContent='All';
  const none=document.createElement('button');none.className='btn';none.textContent='None';
  tools.append(search,recommended,all,none);
  const list=document.createElement('div');
  Object.assign(list.style,{overflowY:'auto',padding:'4px 12px',minHeight:'120px',maxHeight:'55vh'});
  const rows=[];
  const updateCount=()=>{count.textContent=rows.filter(x=>x.check.checked).length+' / '+rows.length+' selected';};
  const count=document.createElement('span');
  count.style.cssText='color:var(--fg-dim);font-size:12px;margin-right:auto';
  for(const assembly of assemblies){
    const label=document.createElement('label');
    label.style.cssText='display:flex;align-items:center;gap:8px;padding:6px 2px;border-bottom:1px solid var(--brd);cursor:pointer;min-height:28px';
    const check=document.createElement('input');check.type='checkbox';check.checked=!!assembly.included_by_default;check.addEventListener('change',updateCount);
    const name=document.createElement('span');name.textContent=String(assembly.name||assembly.assembly||'Unknown.dll');name.style.cssText='flex:1;overflow-wrap:anywhere';
    const meta=document.createElement('span');meta.textContent=String(assembly.class_count||0)+' types';meta.style.cssText='color:var(--fg-dim);font-size:12px;white-space:nowrap';
    label.append(check,name,meta);list.appendChild(label);rows.push({label,check,name,defaultChecked:!!assembly.included_by_default});
  }
  search.addEventListener('input',()=>{const q=search.value.trim().toLowerCase();for(const row of rows)row.label.style.display=row.name.textContent.toLowerCase().includes(q)?'flex':'none';});
  recommended.onclick=()=>{for(const row of rows)row.check.checked=row.defaultChecked;updateCount();};
  all.onclick=()=>{for(const row of rows)row.check.checked=true;updateCount();};
  none.onclick=()=>{for(const row of rows)row.check.checked=false;updateCount();};
  const footer=document.createElement('div');
  footer.style.cssText='display:flex;align-items:center;gap:8px;padding:10px 12px;border-top:1px solid var(--brd)';
  const cancel=document.createElement('button');cancel.className='btn';cancel.textContent='Cancel';cancel.onclick=()=>overlay.remove();
  const download=document.createElement('button');download.className='btn btn-grn';download.textContent='Download ZIP';
  download.onclick=async()=>{
    const selected=rows.filter(x=>x.check.checked).map(x=>x.name.textContent);
    if(!selected.length){notice('Select at least one assembly');return;}
    const advanced=advancedCheck.checked;
    const scope=selected.join(',');
    const endpoint='/api/dump/dummy.zip?include='+encodeURIComponent(scope)+(advanced?'&advanced=1':'');
    download.disabled=true;
    try{
      if(await assembly_download(endpoint,advanced?'BNMExplorer-DummyDll-Advanced.zip':'BNMExplorer-DummyDll.zip',scope))overlay.remove();
    }finally{download.disabled=false;}
  };
  footer.append(count,cancel,download);
  panel.append(header,note,advancedRow,tools,list,footer);overlay.appendChild(panel);
  overlay.addEventListener('click',event=>{if(event.target===overlay)overlay.remove();});
  document.body.appendChild(overlay);updateCount();search.focus();
}

function clear_console(){document.getElementById('lua-output').textContent='';}

async function stop_lua(){
  let out=document.getElementById('lua-output');
  try{await fetch('/api/lua/stop',{method:'POST'});out.textContent+='> Tasks stopped\n';}catch(e){out.textContent+='Error: '+e.message+'\n';}
  out.scrollTop=out.scrollHeight;
}

async function reset_lua(){
  let out=document.getElementById('lua-output');
  try{await fetch('/api/lua/reset',{method:'POST'});out.textContent+='> Lua state reset\n';}catch(e){out.textContent+='Error: '+e.message+'\n';}
  out.scrollTop=out.scrollHeight;
}

let polling_lua=false;
async function poll_lua(){
  if(polling_lua||document.hidden)return;
  polling_lua=true;
  try{
    let d=await fetch('/api/lua/poll').then(r=>r.json());
    if(d.output){
      if(ue('debug').checked)ue_log(d.output);
      ws_log(d.output);
    }
  }catch(e){}finally{polling_lua=false;}
}

setInterval(()=>{if(ue('debug').checked||document.getElementById('pnl-lua').classList.contains('active'))poll_lua()},1000);

let dump_timer=null;
async function open_dump(){
  document.getElementById('dumpModal').classList.add('open');
  document.getElementById('dump-text').textContent='';
  ['dump-copy','dump-dl'].forEach(i=>document.getElementById(i).style.display='none');
  document.getElementById('dump-cancel').style.display='inline-flex';
  document.getElementById('dump-progress').textContent='Starting...';
  let r=await fetch('/api/scene/dump/start',{method:'POST'}).then(r=>r.json()).catch(()=>null);
  if(!r||(!r.ok&&!/dump.*already running/i.test(r.error||''))){
    document.getElementById('dump-progress').textContent='Failed: '+(r&&r.error?r.error:'no response');
    document.getElementById('dump-cancel').style.display='none';
    return;
  }
  if(dump_timer)clearInterval(dump_timer);
  dump_timer=setInterval(dump_poll,700);
}

async function dump_poll(){
  let s=await fetch('/api/scene/dump/status').then(r=>r.json()).catch(()=>null);
  let pr=document.getElementById('dump-progress');
  if(!s){pr.textContent='Cannot read progress. Retrying…';return;}
  if(s.running){
    pr.textContent=`Dumping ${s.processed} / ${s.total} objects, ${(s.size/1024).toFixed(0)} KB`;
    return;
  }
  if(!s.done)return;
  clearInterval(dump_timer);dump_timer=null;
  document.getElementById('dump-cancel').style.display='none';
  pr.textContent=`Done: ${s.processed} objects, ${(s.size/1024).toFixed(0)} KB${s.error?' ('+s.error+')':''}`;
  let t=await fetch('/api/scene/dump/result?preview=1').then(r=>r.text()).catch(()=>'');
  let shown=t.length>600000?t.slice(0,600000)+'\n... preview truncated, use .txt to get everything':t;
  document.getElementById('dump-text').textContent=shown;
  document.getElementById('dump-copy').style.display='inline-flex';
  document.getElementById('dump-dl').style.display='inline-flex';
}

async function dump_cancel(){
  await fetch('/api/scene/dump/cancel',{method:'POST'}).catch(()=>{});
}

function dump_download(){
  let a=document.createElement('a');
  a.href='/api/scene/dump/result?download=1';a.download='scene_dump.txt';a.click();
}

async function dump_copy(){
  const t=document.getElementById('dump-text').textContent;
  try{await navigator.clipboard.writeText(t);}catch(e){
    let ta=document.createElement('textarea');ta.value=t;document.body.appendChild(ta);ta.select();document.execCommand('copy');ta.remove();
  }
}

function close_dump(e){
  if(!e||e.target===document.getElementById('dumpModal')){
    document.getElementById('dumpModal').classList.remove('open');
  }
}

let freeze_request=0,freeze_changing=false;

async function refresh_freeze(){
  if(freeze_changing||document.hidden)return;
  const request=++freeze_request;
  try{
    const response=await fetch('/api/freeze',{cache:'no-store'});
    if(!response.ok)return;
    const data=await response.json();
    if(request===freeze_request&&typeof data.frozen==='boolean')apply_freeze_ui(data.frozen,data);
  }catch(error){}
}

function apply_freeze_ui(on,d){
  let b=document.getElementById('btn-freeze');
  let l=document.getElementById('freeze-lbl');
  if(!b)return;
  b.classList.toggle('active',!!on);
  l.textContent=on?`Frozen (${(d&&d.blocked_destroy||0)+(d&&d.blocked_scene||0)})`:'Freeze';
}

async function toggle_freeze(){
  if(freeze_changing)return;
  const button=document.getElementById('btn-freeze');
  const on=!button.classList.contains('active');
  freeze_changing=true;
  button.disabled=true;
  ++freeze_request;
  try{
    const response=await fetch('/api/freeze',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({on})});
    const data=await response.json();
    if(!response.ok||!data.ok||typeof data.frozen!=='boolean')throw Error(data.error||'Request failed');
    apply_freeze_ui(data.frozen,data);
  }catch(error){notice('Freeze failed: '+error.message);}
  finally{freeze_changing=false;button.disabled=false;}
}

setInterval(()=>{if(document.getElementById('btn-freeze')&&document.getElementById('btn-freeze').classList.contains('active'))refresh_freeze();},2000);
refresh_freeze();

let calls_seq=0;
let calls_items=[];
let calls_methods=[];
let calls_timer=null,calls_polling=false,calls_poll_controller=null;
let calls_poll_interval=800,calls_poll_wake=false;
let calls_status_request=0,calls_clear_pending=false,calls_callers_request=0,calls_methods_request=0,calls_methods_total=0;
let calls_paused=false;
let calls_time_origin=null;
const calls_search_cache=new WeakMap();
const calls_max_ui=4000;
const calls_recent=new Map();
function calls_remember_latest(row){
  calls_recent.delete(row.m);
  calls_recent.set(row.m,row);
  if(calls_recent.size>2048)calls_recent.delete(calls_recent.keys().next().value);
}
function calls_latest_archive(){
  if(!document.getElementById('calls-latest')?.checked)return [];
  const first=calls_items[0]?.s??Infinity;
  return Array.from(calls_recent.values()).filter(row=>row.s<first);
}
let calls_log_session=null,calls_log_generation=null,calls_log_latest=0,calls_log_retained=null;
let calls_log_gaps=0,calls_ui_evicted=0,calls_ui_removed=0,calls_visible_count=0;
let calls_log_stale=true,calls_status_stale=true,calls_last_status=null;

function calls_reset_log(cursor=0){
  calls_recent.clear();
  calls_items=[];calls_seq=cursor;calls_time_origin=null;calls_log_latest=cursor;
  calls_log_gaps=0;calls_ui_evicted=0;calls_ui_removed=0;calls_visible_count=0;calls_log_retained=null;
}

function calls_ingest_log(data){
  const latest=data.latest??data.seq,cursor=data.seq;
  if(!Array.isArray(data.items)||!Number.isSafeInteger(latest)||!Number.isSafeInteger(cursor)||cursor<0||latest<cursor)throw Error('Invalid log cursor');
  const identified=typeof data.session==='string'&&Number.isSafeInteger(data.generation);
  const baseline=Number.isSafeInteger(data.cleared_through)&&data.cleared_through>=0&&data.cleared_through<=cursor?data.cleared_through:0;
  const changed=identified&&calls_log_session!==null&&(data.session!==calls_log_session||data.generation!==calls_log_generation);
  if(changed||latest<calls_seq){
    calls_reset_log(baseline);
    if(identified){calls_log_session=data.session;calls_log_generation=data.generation;}
    calls_log_latest=latest;
    calls_log_retained=Number.isSafeInteger(data.retained)?data.retained:null;
    return true;
  }
  const initial=identified&&calls_log_session===null;
  let previous=initial?Math.max(calls_seq,baseline):calls_seq;
  if(cursor<previous)throw Error('Log cursor regressed');
  for(const row of data.items){
    if(!row||!Number.isSafeInteger(row.s)||row.s<=previous||row.s>cursor)throw Error('Invalid log sequence');
    previous=row.s;
  }
  if(initial){
    calls_log_session=data.session;calls_log_generation=data.generation;
    calls_seq=Math.max(calls_seq,baseline);
  }
  previous=calls_seq;
  for(const row of data.items){
    calls_log_gaps+=row.s-previous-1;previous=row.s;
    if(data.methods&&data.methods[row.m])Object.assign(row,data.methods[row.m]);
    calls_remember_latest(row);
  }
  calls_log_gaps+=cursor-previous;
  if(data.items.length){
    if(calls_time_origin===null)calls_time_origin=data.items[0].t;
    const merged=calls_items.concat(data.items);
    calls_ui_evicted+=Math.max(0,merged.length-calls_max_ui);
    calls_items=merged.slice(-calls_max_ui);
  }
  calls_seq=cursor;
  calls_log_latest=latest;
  calls_log_retained=Number.isSafeInteger(data.retained)?data.retained:null;
  return data.items.length>0;
}

function calls_refresh_log_summary(){
  const marker=document.getElementById('calls-log-coverage');
  if(!marker)return;
  const backlog=Math.max(0,calls_log_latest-calls_seq);
  const archive=calls_latest_archive().length;
  let text=calls_visible_count+' / '+(calls_items.length+archive)+' rows';
  if(archive)text+=' · '+archive+' older method samples';
  if(calls_items.length+archive>calls_visible_count)text+=' · '+(calls_items.length+archive-calls_visible_count)+' hidden by filter';
  if(calls_log_retained!==null)text+=' · '+calls_log_retained+' on device';
  if(backlog)text+=' · '+backlog+' pending';
  if(calls_log_gaps)text+=' · '+calls_log_gaps+' missing';
  if(calls_ui_evicted)text+=' · '+calls_ui_evicted+' evicted from browser';
  if(calls_ui_removed)text+=' · '+calls_ui_removed+' removed by Ignore';
  if(marker.textContent!==text)marker.textContent=text;
}

function calls_panel_active(){
  return !!document.getElementById('pnl-calls')?.classList.contains('active');
}
function calls_next_poll_delay(current,activity,failed){
  if(activity)return 800;
  if(failed)return Math.min(3200,Math.max(1600,current*2));
  return Math.min(3200,Math.max(800,current+800));
}
function calls_poll_activity(previous,current,new_rows){
  if(new_rows||calls_log_latest>calls_seq)return true;
  if(!current)return false;
  if(current.job?.running||current.scene?.queued>0)return true;
  if(!previous)return true;
  if(current.paused!==previous.paused)return true;
  const keys=current.paused?['recorded','occupied','hooked']:['hits','recorded','muted','dropped','occupied','hooked'];
  if(keys.some(key=>current[key]!==previous[key]))return true;
  return ['classes','matched','queued','hooked','failed'].some(key=>current.scene?.[key]!==previous.scene?.[key]);
}
function calls_schedule_poll(delay){
  if(calls_timer!==null)clearTimeout(calls_timer);
  calls_timer=null;
  if(!calls_panel_active()||document.hidden)return;
  calls_timer=setTimeout(()=>{calls_timer=null;calls_tick();},delay);
}
function calls_on_show(){
  calls_poll_interval=800;
  if(calls_timer!==null)clearTimeout(calls_timer);
  calls_timer=null;
  if(!calls_panel_active()||document.hidden)return;
  if(calls_polling){calls_poll_wake=true;return;}
  calls_tick();
}
document.addEventListener('visibilitychange',()=>{
  if(document.hidden){
    if(calls_timer!==null)clearTimeout(calls_timer);
    calls_timer=null;
    calls_poll_controller?.abort();
  }else if(calls_panel_active())calls_on_show();
});

async function calls_tick(){
  if(!calls_panel_active()||document.hidden){
    if(calls_timer!==null)clearTimeout(calls_timer);
    calls_timer=null;return;
  }
  if(calls_polling)return;
  calls_polling=true;
  const feed=document.getElementById('calls-feed');
  const controller=new AbortController();
  calls_poll_controller=controller;
  const timeout=setTimeout(()=>controller.abort(),6000);
  let activity=false,failed=false,high_volume=false;
  try{
    const epoch=calls_epoch;
    const previous=calls_last_status;
    const response=await fetch('/api/calls/log?since='+calls_seq+'&compact=1',{signal:controller.signal,cache:'no-store'});
    const data=await response.json();
    if(response.ok===false||data.error||!Array.isArray(data.items))throw Error(data.error||'Log unavailable');
    if(epoch!==calls_epoch){activity=true;return;}
    high_volume=data.items.length>=480;
    const new_rows=calls_ingest_log(data);
    if(new_rows)calls_render();
    else calls_refresh_log_summary();
    calls_log_stale=false;
    feed.textContent='Log connected';
    feed.removeAttribute('data-stale');
    await calls_poll_status(controller.signal);
    activity=calls_poll_activity(previous,calls_last_status,new_rows||data.items.length>0);
    failed=calls_status_stale;
    if(!failed&&calls_last_status?.session===calls_log_session&&calls_last_status.generation===calls_log_generation)
      calls_log_latest=Math.max(calls_log_latest,calls_last_status.latest||0);
  }catch(error){
    if(!document.hidden&&calls_panel_active()){
      calls_log_stale=true;failed=true;
      calls_status_stale=true;
      const marker=document.getElementById('calls-status-state');
      if(marker)marker.textContent='Offline';
      feed.textContent='Log unavailable';
      feed.setAttribute('data-stale','');
    }
  }finally{
    clearTimeout(timeout);
    if(calls_poll_controller===controller)calls_poll_controller=null;
    calls_polling=false;
    const wake=calls_poll_wake;calls_poll_wake=false;
    calls_poll_interval=!failed&&calls_log_latest-calls_seq>=240?80:!failed&&(high_volume||calls_log_latest>calls_seq)?400:wake?800:calls_next_poll_delay(calls_poll_interval,activity,failed);
    if(!calls_log_stale&&calls_panel_active()&&!document.hidden)feed.textContent='Log connected · refresh '+(calls_poll_interval/1000).toFixed(1)+' s';
    calls_schedule_poll(wake?0:calls_poll_interval);
  }
}

async function calls_poll_status(signal){
  const request=++calls_status_request;
  const marker=document.getElementById('calls-status-state');
  const s=await fetch('/api/calls/status',{signal,cache:'no-store'}).then(r=>r.ok?r.json():null).catch(()=>null);
  if(request!==calls_status_request)return;
  if(!s||typeof s.hooked!=='number'||typeof s.capacity!=='number'){
    calls_status_stale=true;
    marker.textContent='Status unavailable';
    return;
  }
  calls_status_stale=false;
  calls_last_status=s;
  marker.textContent='';
  calls_paused=s.paused;
  const total=document.getElementById('calls-total-limit');
  if(total && document.activeElement!==total && s.total_limit!=null)total.value=s.total_limit;
  const rate=document.getElementById('calls-limit');
  if(rate && document.activeElement!==rate && s.limit!=null)rate.value=s.limit;
  const retention=document.getElementById('calls-retention');
  if(retention&&document.activeElement!==retention&&s.max_log!=null)retention.value=s.max_log;
  let pb=document.getElementById('calls-pause-btn');
  const pause_markup=s.paused?' Resume':' Pause';
  if(pb.innerHTML!==pause_markup)pb.innerHTML=pause_markup;
  calls_scene_on=!!(s.scene&&s.scene.on);
  for(const key of ['calls-seconds','calls-capacity','calls-auto','scene_classes']){
    const control=document.getElementById(key);
    if(control)control.disabled=calls_scene_on;
  }
  let sb=document.getElementById('calls-scene-btn');
  const scene_markup=calls_scene_on?' Stop scene':' Watch scene';
  if(sb&&sb.innerHTML!==scene_markup)sb.innerHTML=scene_markup;
  let st=`${s.hooked} methods watched · ${s.capacity?'limit '+s.capacity:'unlimited'}`;
  if(Number.isSafeInteger(s.ignored))st+=' · '+s.ignored+' ignored';
  if(s.paused)st+=' · capture paused';
  if(s.scene?.on&&s.scene.queued)st+=' · '+s.scene.queued+' queued';
  if(s.scene?.ignore_left)st+=(s.scene.mute_active?' · Learning ignores ':' · Starting in ')+s.scene.ignore_left+'s';
  else if(s.scene?.preparing)st+=' · Preparing scene';
  st+='<span class="calls_detail">';
  if(Number.isSafeInteger(s.hits)&&Number.isSafeInteger(s.recorded)&&Number.isSafeInteger(s.muted)&&Number.isSafeInteger(s.dropped))
    st+=` | ${s.hits} hits · ${s.recorded} recorded · ${s.muted} muted · ${s.dropped} dropped`;
  st+=` | ${s.callback_errors||0} capture errors · ${s.busy||0} busy · ${s.reentered||0} reentrant`;
  if(s.unsafe_skipped)st+=' · '+s.unsafe_skipped+' unsafe skips (session)';
  if(s.installed)st+=' · '+s.installed+' installed (session)';
  if(s.reasons?.L5)st+=' · '+s.reasons.L5+' device evictions';
  if(s.reasons?.L1)st+=' · '+s.reasons.L1+' over method limit';
  if(s.throttled)st+=' · '+s.throttled+' over total limit';
  if(s.capacity&&s.hooked>=s.capacity)st+=' · Limit reached.';
  if(s.scene&&s.scene.on)st+=` | scene: ${s.scene.matched??s.scene.classes} of ${s.scene.classes} classes matched, ${s.scene.excluded||0} lifecycle/constructor exclusions, ${s.scene.queued} queued, ${s.scene.failed} skipped`;
  if(s.scene?.on&&s.scene.enumeration_failed)st+=' | Unity did not return a MonoBehaviour array. Retry after the scene loads.';

  if(s.targets&&s.targets.length)st+=' | '+s.targets.map(t=>`${esc(t.label)} (${t.count}) <a href="#" style="color:var(--mth)" onclick="calls_unwatch(${t.id});return false;">x</a>`).join(', ');
  st+='</span>';
  if(s.scene?.main_thread_error)st+=' | '+esc(s.scene.main_thread_error);
  if(s.job&&s.job.running)st+=` | hooking ${s.job.done}/${s.job.total} (ok ${s.job.hooked}, failed ${s.job.failed})`;
  else if(s.job&&s.job.error)st+=' | '+esc(s.job.error);
  const status_view=document.getElementById('calls-status');
  if(status_view.calls_markup!==st){status_view.innerHTML=st;status_view.calls_markup=st;}
}

async function calls_watch(){
  let ns=document.getElementById('calls-ns').value.trim();
  let cls=document.getElementById('calls-cls').value.trim();
  if(!cls){notice('Enter a class name');return;}
  let r=await fetch('/api/calls/watch',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({asm:'',ns,cls})}).then(r=>r.json()).catch(()=>({error:'request failed'}));
  if(r.error)notice(r.error);
  calls_on_show();
}

let calls_scene_on=false,calls_switching=false;
async function calls_toggle_scene(){
  if(calls_switching)return;
  let on=!calls_scene_on;
  const capacity=document.getElementById('calls-capacity').valueAsNumber;
  const ignore_seconds=document.getElementById('calls-seconds')?.valueAsNumber??0;
  const mute_active=document.getElementById('calls-start-mode')?.value!=='delay';
  if(on&&(!Number.isInteger(ignore_seconds)||ignore_seconds<0||ignore_seconds>86400))return notice('Enter 0–86400 seconds.');
  if(on){
    if(!Number.isSafeInteger(capacity)||capacity<0)return notice('Enter a whole number or 0 for unlimited.');
    if((capacity===0||capacity>64)&&!confirm('Watching more than 64 methods can cause lag or crash the game. Continue?'))return;
  }
  let auto=document.getElementById('calls-auto').checked;
  const button=document.getElementById('calls-scene-btn');
  calls_switching=true;
  if(button)button.disabled=true;
  try{
    let r=await fetch('/api/calls/scene',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({on,auto,capacity,ignore_seconds,mute_active,classes:document.getElementById('scene_classes').value.trim()})}).then(r=>r.json()).catch(()=>null);
    if(!r||r.error){notice(r?.error||'Request failed');return;}
    if(typeof r.on==='boolean')calls_scene_on=r.on;
    calls_on_show();
    await calls_poll_status();
  }finally{
    calls_switching=false;
    if(button)button.disabled=false;
  }
}

async function calls_unwatch(target){
  await fetch('/api/calls/unwatch',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({target})});
  calls_on_show();calls_poll_status();
}

async function calls_toggle_pause(){
  let r=await fetch('/api/calls/pause',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({paused:!calls_paused})}).then(r=>r.json());
  calls_paused=r.paused;calls_on_show();calls_poll_status();
}

async function calls_clear(){
  if(calls_clear_pending)return;
  calls_clear_pending=true;
  const button=document.getElementById('calls-clear');
  button.disabled=true;
  try{
    const response=await fetch('/api/calls/clear',{method:'POST'});
    const data=await response.json();
    if(!response.ok||!data.ok)throw Error(data.error||'Request failed');
    ++calls_epoch;
    calls_reset_log(Number.isSafeInteger(data.seq)?data.seq:0);
    if(typeof data.session==='string'&&Number.isSafeInteger(data.generation)){calls_log_session=data.session;calls_log_generation=data.generation;}
    calls_render();
  }catch(error){notice('Could not clear calls: '+error.message);}
  finally{calls_clear_pending=false;button.disabled=false;}
}

async function calls_config(){
  const rate=document.getElementById('calls-limit');
  const total=document.getElementById('calls-total-limit');
  const retention=document.getElementById('calls-retention');
  if(!rate.reportValidity()||!total.reportValidity()||!retention.reportValidity())return;
  const limit=rate.valueAsNumber,total_limit=total.valueAsNumber;
  if(!Number.isInteger(limit)||!Number.isInteger(total_limit))return;
  try{
    const response=await fetch('/api/calls/config',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({limit,total_limit,max_log:retention.valueAsNumber})});
    const data=await response.json();
    if(!response.ok||!data.ok)throw Error(data.error||'Request failed');
  }catch(error){notice('Could not change capture limits: '+error.message);}
}

let calls_epoch=0;
async function calls_ignore_one(id,ignored){
  const payload=id===null?{all:true,ignored}:{ids:[id],ignored};
  try{
    const response=await fetch('/api/calls/ignore',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(payload)});
    const result=await response.json();
    if(!response.ok||!result.ok||result.changed===0)throw Error(result.error||'No active method matched. Refresh Methods.');
    ++calls_epoch;
    if(ignored){
      const before=calls_items.length;
      calls_items=id===null?[]:calls_items.filter(item=>item.m!==id);
      if(id===null)calls_recent.clear();else calls_recent.delete(id);
      calls_ui_removed+=before-calls_items.length;
    }
    calls_render();
    if(document.getElementById('callsMethodsModal').classList.contains('open'))calls_show_methods(document.getElementById('ignored_only').checked);
  }catch(error){notice('Cannot change logging. '+error.message);}
}
function calls_ignore_all(ignored){return calls_ignore_one(null,ignored);}
let calls_query_timer,calls_query_id=0;
function calls_method_summary(m,oldest){
  const flags=[];
  if(m.i)flags.push(m.failures>=3?'disabled after errors':'ignored');
  if(!m.n)flags.push('no observed hits');
  if(m.stride===0)flags.push('count only');
  if(m.last_seq&&m.last_seq<oldest)flags.push('last record evicted on device');
  for(const [key,label] of [['method_limit','method limit'],['global_limit','global limit'],['lock_busy','busy'],['slow','slow'],['errors','errors'],['ignored_hits','ignored'],['paused_hits','paused'],['stale_hits','stale']]){
    if(m[key])flags.push(m[key]+' '+label);
  }
  return [m.n+' hits',(m.filtered||0)+' filtered',(m.recorded??'-')+' recorded',(m.muted||0)+' muted',(m.d||0)+' dropped',...flags].join(' · ');
}
function calls_reason_search(){
  clearTimeout(calls_query_timer);
  ++calls_query_id;
  calls_query_timer=setTimeout(()=>calls_reasons(0),200);
}
async function calls_reasons(offset){
  const id=++calls_query_id,el=name=>document.getElementById('calls_'+name);
  el('reasons_modal').classList.add('open');
  const q=el('reason_query').value.trim();
  const live=el('matches_live');
  live.textContent=q?'Checking active methods…':'Enter a method name to check live counters.';
  if(q)calls_read_detail('/api/calls/methods').then(result=>{
    if(id!==calls_query_id)return;
    if(!Array.isArray(result?.methods)){live.textContent='Active method list unavailable';return}
    const matches=result.methods.filter(m=>(m.c+'::'+m.f+' '+(m.aliases||[]).join(' ')).toLowerCase().includes(q.toLowerCase()));
    live.replaceChildren();
    live.textContent=matches.length+' active matches'+(result.total>result.methods.length?' · incomplete list':'');
    for(const m of matches.slice(0,40)){
      const line=document.createElement('div');
      line.textContent=m.c+'::'+m.f+' · '+calls_method_summary(m,result.oldest);
      live.append(line);
    }
  });
  const data=await fetch('/api/calls/reasons?q='+encodeURIComponent(q)+'&offset='+offset,{cache:'no-store'}).then(r=>r.ok?r.json():null).catch(()=>null);
  if(id!==calls_query_id)return;
  if(!data){el('refusals').textContent='Diagnostics unavailable';return}

  const labels=['frame','instructions','leaf/stack','mapping','excluded','signature','scene callback','component scope','shared','capacity','conflict','journal'];
  const losses=['method limit','global limit','lock busy','format timeout','evicted rows','muted/paused'];
  const counts=(prefix,names)=>names.map((label,i)=>prefix+(i+1)+' '+label+' '+(prefix==='N'&&i===7?'unknown':data[prefix+(i+1)])).join(' · ');
  el('totals').textContent=counts('N',labels)+' | '+counts('L',losses);
  el('match').textContent=(data.rows.length?1:0)+'-'+(offset+data.rows.length)+' / '+data.matches+' · '+data.evicted+' older refusals removed';
  const out=el('refusals');
  if(!offset){out.replaceChildren();out.scrollTop=0}
  out.insertAdjacentHTML('beforeend',data.rows.map(row=>'<div style="padding:6px"><b>'+esc(row.code)+'</b> '+esc(row.method)+' · '+esc(row.detail)+'</div>').join('')||'No matching refusals');
  if(data.rows.length&&offset+data.rows.length<data.matches)load_near_end(out,()=>calls_reasons(offset+data.rows.length));

}
async function calls_show_methods(only=false){
  const request=++calls_methods_request;
  const heading=document.getElementById('callsMethodsTitle');
  const list=document.getElementById('callsMethodsList');
  document.getElementById('ignored_only').checked=only;
  document.getElementById('callsMethodsModal').classList.add('open');
  heading.textContent='Loading methods…';
  try{
    const response=await fetch('/api/calls/methods',{cache:'no-store'});
    const data=await response.json();
    if(request!==calls_methods_request)return;
    if(!response.ok||!Array.isArray(data.methods))throw Error('Methods unavailable');
    calls_methods=data.methods;
    calls_methods_total=Number.isInteger(data.total)?data.total:data.methods.length;
    calls_render_methods();
  }catch(error){
    if(request!==calls_methods_request)return;
    heading.textContent='Methods unavailable';
    list.textContent='Could not load methods. Open Manage methods to retry.';
  }
}

async function calls_set_mode(id,select){
  const stride=select.value==='sample'?Number(await ask_value('Sample calls','Record one call every N hits','10',{min:2,max:100000})):Number(select.value);
  if(Number.isInteger(stride)&&stride>=0&&stride<=100000&&(select.value!=='sample'||stride>1)){
    const result=await fetch('/api/calls/mode',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({id,stride})}).catch(()=>null);
    if(!result?.ok)notice('Could not update capture mode');
  }
  calls_show_methods(document.getElementById('ignored_only').checked);
}
function calls_render_methods(){
  let q=(document.getElementById('callsMethodsFilter').value||'').toLowerCase();
  const matching=calls_methods.filter(m=>!document.getElementById('ignored_only').checked||m.i).filter(m=>!q||(m.c+'::'+m.f+' '+(m.aliases||[]).join(' ')).toLowerCase().includes(q));
  const list=matching.slice(0,600);
  document.getElementById('callsMethodsTitle').textContent='Hooked methods ('+calls_methods_total+')'
    +(matching.length>list.length?' · Showing '+list.length+' of '+matching.length+' matches. Refine filter.':'')
    +(calls_methods_total>calls_methods.length?' · '+calls_methods.length+' returned':'');
  document.getElementById('callsMethodsList').innerHTML=list.map(m=>`<div class="calls-m${m.i?' ign':''}">
    <select aria-label="Capture mode" onchange="calls_set_mode(${m.id},this)"><option value="1">Full</option><option value="0" ${m.stride===0?'selected':''}>Count</option><option value="sample" ${m.stride>1?'selected':''}>Sample${m.stride>1?' 1/'+m.stride:''}</option></select>
    <button class="btn" onclick="calls_ignore_one(${m.id},${!m.i})">${m.i?'Resume':'Ignore'}</button>
    <span style="flex:1;overflow:hidden;text-overflow:ellipsis;"><span style="color:var(--type)">${esc(m.c)}</span>::<span style="color:var(--mth);font-weight:700;">${esc(m.f)}</span>(${esc(m.p)})${m.aliases?.length?' · Ambiguous: '+esc(m.aliases.join(', ')):''}</span>
    ${m.address?native_button(m.address):''}<span class="call_stats">${esc(calls_method_summary(m,calls_last_status?.oldest))}</span></div>`).join('')||'<div style="padding:20px;text-align:center;color:var(--fg-dim);">No hooked methods</div>';
}




const ws={entries:[],open:[],active:null,buf:Object.create(null),expanded:{},sel_dir:'',side:'files',info:null,ready:false,zip_name:'workspace',large:false};
const ws_large_line_limit=3000,ws_large_char_limit=180000;

function ws_esc(t){return String(t).replace(/&/g,'&amp;').replace(/</g,'&lt;').replace(/>/g,'&gt;').replace(/"/g,'&quot;');}
function ws_log(t){
  const o=document.getElementById('lua-output');
  const end=o.scrollTop+o.clientHeight>=o.scrollHeight-8;
  o.append(document.createTextNode(String(t).slice(-131072)+'\n'));
  if(o.childNodes.length>256||Array.from(o.childNodes).reduce((n,c)=>n+(c.length||0),0)>196608)o.textContent=o.textContent.slice(-131072);
  if(end)o.scrollTop=o.scrollHeight;
}

async function ws_api(url,opts){
  let r=await fetch(url,opts);
  let d=null;
  try{d=await r.json();}catch(e){}
  if(!r.ok||(d&&d.error))throw new Error((d&&d.error)||('HTTP '+r.status));
  return d;
}
function ws_post(url,obj){return ws_api(url,{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(obj)});}

const ws_dialog_queue=[];
let ws_dialog_active=false;
function ws_dialog(o){
  return new Promise(resolve=>{
    ws_dialog_queue.push([o,resolve]);
    ws_next_dialog();
  });
}

function ws_next_dialog(){
  if(ws_dialog_active||!ws_dialog_queue.length)return;
  ws_dialog_active=true;
  const [o,resolve]=ws_dialog_queue.shift();
  const m=document.getElementById('wsModal');
  const inp=document.getElementById('wsModalInput');
  const ok=document.getElementById('wsModalOk');
  const cancel=document.getElementById('wsModalCancel');
  document.getElementById('wsModalTitle').textContent=o.title||'';
  document.getElementById('wsModalMsg').textContent=o.message||'';
  inp.style.display=o.input!==undefined?'block':'none';
  inp.value=o.input||'';
  ok.textContent=o.ok||'OK';
  ok.className='btn '+(o.danger?'btn-red':'btn-grn');
  cancel.style.display=o.alert?'none':'';
  let timer=0;
  function done(value){
    clearTimeout(timer);
    m.classList.remove('open');
    ok.onclick=null;cancel.onclick=null;inp.onkeydown=null;m.onclick=null;
    ws_dialog_active=false;
    resolve(value);
    ws_next_dialog();
  }
  ok.onclick=()=>done({ok:true,value:inp.value});
  cancel.onclick=()=>done({ok:false});
  m.onclick=e=>{if(e.target===m)done({ok:false});};
  inp.onkeydown=e=>{if(e.key==='Enter')done({ok:true,value:inp.value});if(e.key==='Escape')done({ok:false});};
  m.classList.add('open');
  if(o.input!==undefined)timer=setTimeout(()=>{inp.focus();inp.select();},40);
}

function ws_toggle_sidebar(){document.getElementById('ws-side').classList.toggle('show');}

function ws_side_tab(t){
  ws.side=t;
  document.getElementById('ws-stab-files').classList.toggle('active',t==='files');
  document.getElementById('ws-stab-zips').classList.toggle('active',t==='zips');
  document.getElementById('ws-files-pane').style.display=t==='files'?'flex':'none';
  document.getElementById('ws-zips-pane').style.display=t==='zips'?'flex':'none';
  document.getElementById('ws-stab-autorun').classList.toggle('active',t==='autorun');
  document.getElementById('ws-autorun-pane').style.display=t==='autorun'?'flex':'none';
  document.getElementById('ws-stab-gfiles').classList.toggle('active',t==='gfiles');
  document.getElementById('ws-gfiles-pane').style.display=t==='gfiles'?'flex':'none';
  document.getElementById('ws-stab-tasks').classList.toggle('active',t==='tasks');
  document.getElementById('ws-tasks-pane').style.display=t==='tasks'?'flex':'none';
  if(t==='zips')ws_refresh_zips();
  if(t==='autorun')autorun_refresh();
  if(t==='gfiles'&&!document.getElementById('gf-path').value)gf_load('');
  if(t==='tasks')ws_tasks_poll();
}

let ws_tasks_seq=0;
async function ws_tasks_poll(){
  const seq=++ws_tasks_seq;
  const status=document.getElementById('ws-tasks-status');
  const list=document.getElementById('ws-task-list');
  try{
    const response=await fetch('/api/lua/tasks',{cache:'no-store'});
    const data=await response.json();
    if(seq!==ws_tasks_seq)return;
    if(!response.ok)throw new Error(data.error||'request failed');
    list.textContent='';
    if(!data.runtime_ready){
      status.textContent='Lua runtime is not initialized.';
      return;
    }
    status.textContent=data.tasks.length+' active Lua task'+(data.tasks.length===1?'':'s');
    if(!data.tasks.length){
      list.textContent='No scheduled Lua tasks.';
      return;
    }
    for(const task of data.tasks){
      const row=document.createElement('div');
      row.style.cssText='display:flex;align-items:center;gap:6px;flex-wrap:wrap;padding:7px;background:var(--bg);border:1px solid var(--brd);border-radius:var(--rad-md);';
      const description=document.createElement('span');
      description.style.cssText='flex:1;min-width:110px;font-family:var(--mono);font-size:12px;';
      description.textContent='#'+task.id+' · '+(task.paused?'Frozen':'Active')+' · '+(task.repeating?'repeat':'once')+' · '+(task.game_start?'wait for game start':'due '+Number(task.due_in||0).toFixed(2)+'s');
      const toggle=document.createElement('button');
      toggle.className='btn '+(task.paused?'btn-grn':'btn-org');
      toggle.textContent=task.paused?'Resume':'Freeze';
      toggle.onclick=()=>ws_task_action(task.id,task.paused?'resume':'pause');
      const remove=document.createElement('button');
      remove.className='btn btn-red';
      remove.textContent='Delete';
      remove.onclick=()=>ws_task_action(task.id,'cancel');
      row.append(description,toggle,remove);
      list.appendChild(row);
    }
  }catch(error){
    if(seq===ws_tasks_seq)status.textContent='Could not load Lua tasks: '+error.message;
  }
}

async function ws_task_action(id,action){
  if(action==='cancel'){
    const result=await ws_dialog({title:'Delete Lua task',message:'Cancel scheduled Lua task #'+id+'?',ok:'Delete',danger:true});
    if(!result.ok)return;
  }
  try{
    const response=await fetch('/api/lua/tasks',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({id,action})});
    const data=await response.json();
    if(!response.ok||!data.ok)throw new Error(data.error||'request failed');
    await ws_tasks_poll();
  }catch(error){
    document.getElementById('ws-tasks-status').textContent='Task action failed: '+error.message;
  }
}

setInterval(()=>{
  if(!document.hidden&&document.getElementById('tab-lua').classList.contains('active')&&ws.side==='tasks')ws_tasks_poll();
},2000);

let gf_cur='',gf_folder_seq=0,gf_view_seq=0;
async function gf_load(path){
  const seq=++gf_folder_seq;
  ++gf_view_seq;
  document.getElementById('gf-view').style.display='none';
  const d=await fetch('/api/fs/list?path='+encodeURIComponent(path||'')).then(r=>r.json()).catch(()=>null);
  if(seq!==gf_folder_seq)return;
  const list=document.getElementById('gf-list');
  if(!d||d.error||!Array.isArray(d.items)){list.innerHTML='<div class="ws-hint">'+ws_esc(d&&d.error||'File list unavailable. Retry from the app data root.')+'</div>';return;}
  gf_cur=d.path;
  document.getElementById('gf-path').value=d.path;
  list.innerHTML=d.items.map(it=>`<div class="ws-row" data-name="${ws_esc(it.name)}" data-dir="${it.dir?1:0}" onclick="gf_click(this)">${ws_icon(it.name,it.dir)}<span>${ws_esc(it.name)}</span><span style="margin-left:auto;color:var(--fg-mut);">${it.dir?'':it.size}</span></div>`).join('')||'<div class="ws-hint">empty</div>';
}
function gf_up(){
  const i=gf_cur.lastIndexOf('/');
  if(i>0)gf_load(gf_cur.substring(0,i));
}
async function gf_click(el){
  const full=gf_cur+'/'+el.dataset.name;
  if(el.dataset.dir==='1'){gf_load(full);return;}
  const seq=++gf_view_seq;
  const folder_seq=gf_folder_seq;
  const d=await fetch('/api/fs/read?path='+encodeURIComponent(full)).then(r=>r.json()).catch(()=>null);
  if(seq!==gf_view_seq||folder_seq!==gf_folder_seq)return;
  const v=document.getElementById('gf-view');
  v.style.display='block';
  if(!d||d.error)v.textContent='Error: '+(d?d.error:'request failed');
  else if(d.binary){v.textContent='binary file, '+d.size+' bytes.';if(d.size<=16*1024*1024){const a=document.createElement('a');a.href='/api/fs/raw?path='+encodeURIComponent(full);a.style.color='var(--sel2)';a.textContent=' download';v.append(a);}else v.append(' Download limit: 16 MiB.');}
  else v.textContent=d.content+(d.truncated?'\n\n[truncated, '+d.size+' bytes total]':'');
}

let ar_cfg=null;
async function autorun_refresh(){
  const d=await fetch('/api/manager').then(r=>r.json()).catch(()=>null);
  if(!d)return;
  ar_cfg=d;
  const sel=document.getElementById('ar-file');
  const files=ws.entries.filter(e=>!e.dir&&e.lua).map(e=>e.path);
  const cur=d.auto_lua_path||'main.lua';
  if(!files.includes(cur))files.unshift(cur);
  sel.innerHTML=files.map(f=>`<option value="${ws_esc(f)}"${f===cur?' selected':''}>${ws_esc(f)}</option>`).join('');
  document.getElementById('ar-enabled').checked=!!d.auto_lua;
  document.getElementById('ar-full').textContent=d.auto_lua_full_path||'';
  const st=document.getElementById('ar-state');
  st.textContent=d.auto_lua_exists?'file found':'file missing';
  st.style.color=d.auto_lua_exists?'var(--str)':'var(--mth)';
  document.getElementById('ar-output').textContent=(d.last_output&&d.last_output.length)?d.last_output:'-';
}
async function autorun_save(){
  const body={auto_lua:document.getElementById('ar-enabled').checked,auto_lua_path:document.getElementById('ar-file').value||'main.lua'};
  await fetch('/api/manager',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(body)}).catch(()=>{});
  await autorun_refresh();
}
async function autorun_use_open(){
  if(!ws.active||!/\.luab?$/.test(ws.active))return;
  document.getElementById('ar-enabled').checked=true;
  const sel=document.getElementById('ar-file');
  if(![...sel.options].some(o=>o.value===ws.active))sel.add(new Option(ws.active,ws.active));
  sel.value=ws.active;
  await autorun_save();
}
async function autorun_run(){
  const d=await fetch('/api/manager/run_auto_lua',{method:'POST'}).then(r=>r.json()).catch(()=>null);
  document.getElementById('ar-output').textContent=d&&d.output?d.output:(d&&d.error?'Error: '+d.error:'-');
}

async function ws_on_show(){
  if(ws.ready)return;
  try{
    ws.info=await ws_api('/api/ws/info');
    await ws_refresh();
    ws.ready=true;
    if(ws.entries.some(e=>!e.dir&&e.path==='main.lua'))await ws_open_file('main.lua');
    else ws_render_editor();
  }catch(e){ws_log('Workspace error: '+e.message);}
}

async function ws_refresh(){
  let d=await ws_api('/api/ws/tree');
  ws.entries=d.entries||[];
  ws_render_tree();
}

function ws_build_tree(){
  const root={dirs:Object.create(null),files:[],path:''};
  for(const e of ws.entries){
    const parts=e.path.split('/');
    const depth=e.dir?parts.length:parts.length-1;
    let node=root;
    for(let i=0;i<depth;i++){
      const p=parts[i];
      if(!node.dirs[p])node.dirs[p]={dirs:Object.create(null),files:[],path:parts.slice(0,i+1).join('/')};
      node=node.dirs[p];
    }
    if(!e.dir)node.files.push({name:parts[parts.length-1],path:e.path,lua:e.lua!==false&&/\.luab?$/i.test(e.path)});
  }
  return root;
}

function ws_icon(path,folder=false){
  const ext=ws_file_ext(path),kind=ws_file_kind(path);
  const type=folder?'folder':(ext==='lua'||ext==='luab')?'lua':['json','xml','js','cs','py','html','css'].includes(ext)?'code':['zip','rar','7z','gz'].includes(ext)?'archive':kind||'file';
  const marks={lua:'M6 14l3-3m-3 3 3 3m7-6-4 6',text:'M7 11h10M7 14h10M7 17h7',code:'M9 11l-3 3 3 3m6-6 3 3-3 3',archive:'M10 4v3h2v3h-2v3h2v4h-2v-4',audio:'M10 17v-6l6-1v6m-6 1a2 2 0 1 1-2-2h2m6 1a2 2 0 1 1-2-2h2',image:'M5 18l5-6 3 3 2-2 4 5M8 8h2'};
  const color=({folder:'#e2bc73',lua:'#79baff',text:'#ddd',code:'#c797ff',archive:'#ffad69',image:'#76d89b',audio:'#ee92c9'})[type]||'#aaa';
  const outline=folder?'M2 5h8l2 3h10v12H2zM2 10h20':'M4 2h10l6 6v14H4zM14 2v6h6';
  return `<svg class="ui_icon ws_symbol" data-kind="${type}" aria-hidden="true" viewBox="0 0 24 24" fill="none" stroke="${color}" stroke-width="1.7"><path d="${outline} ${marks[type]||''}"/></svg>`;
}
function ws_render_tree(){
  const el=document.getElementById('ws-tree');
  document.getElementById('ws-folder').textContent='Workspace / '+ws.sel_dir;
  const root=ws_build_tree();
  let html='';
  function walk(node,depth){
    for(const dn of Object.keys(node.dirs).sort()){
      const d=node.dirs[dn];
      const open=ws.expanded[d.path]!==false;
      html+=`<div draggable="true" class="ws-row${ws.sel_dir===d.path?' active':''}" style="padding-left:${6+depth*14}px" data-path="${ws_esc(d.path)}" data-dir="1" onclick="ws_row_click(this)">`+
        `${ws_icon(d.path,true)}<span class="nm">${ws_esc(dn)}</span>`+
        `<span class="acts"><button class="ws-ibtn" title="Move or rename" onclick="event.stopPropagation();ws_rename(this.closest('.ws-row').dataset.path)" aria-label="Move or rename">${ws_action_icon('rename','Rename')}</button>`+
        `<button class="ws-ibtn" title="Delete" onclick="event.stopPropagation();ws_delete(this.closest('.ws-row').dataset.path,true)" aria-label="Delete">${ws_action_icon('delete','Delete')}</button></span></div>`;
      if(open)walk(d,depth+1);
    }
    for(const f of node.files.sort((a,b)=>a.name.localeCompare(b.name))){
      const isLua=f.lua;
      const kind=ws_file_kind(f.path);
      const editable=isLua||kind==='text';
      const viewBtn=(kind==='image'||kind==='audio')
        ?`<button class="ws-ibtn" title="Open" onclick="event.stopPropagation();ws_view_file(this.closest('.ws-row').dataset.path)" aria-label="Open">${ws_action_icon('preview','Open')}</button>`
        :'';
      html+=`<div draggable="true" class="ws-row${ws.active===f.path?' active':''}" style="padding-left:${6+depth*14}px" data-path="${ws_esc(f.path)}" data-lua="${isLua?1:0}" onclick="ws_row_click(this)">`+
        `${ws_icon(f.path)}<span class="nm">${ws_esc(f.name)}</span>`+
        `<span class="acts">`+
        `<button class="ws-ibtn" title="Move or rename" onclick="event.stopPropagation();ws_rename(this.closest('.ws-row').dataset.path)" aria-label="Move or rename">${ws_action_icon('rename','Move')}</button>`+
        (ws_file_ext(f.path)==='svg'?`<button onclick="event.stopPropagation();ws_svg(this.closest('.ws-row').dataset.path).then(ws_refresh).catch(ws_log)">PNG</button>`:'')+
        viewBtn+
        (editable?'':`<button class="ws-ibtn" title="Download" onclick="event.stopPropagation();ws_download(this.closest('.ws-row').dataset.path)" aria-label="Download">${ws_action_icon('dump','Download')}</button>`)+
        `<button class="ws-ibtn" title="Delete" onclick="event.stopPropagation();ws_delete(this.closest('.ws-row').dataset.path,false)" aria-label="Delete">${ws_action_icon('delete','Delete')}</button></span></div>`;
    }
  }
  walk(root,0);
  el.innerHTML=html||'<div class="ws-hint">Workspace is empty. Create a file with the button above.</div>';
}

function ws_download(path){
  const a=document.createElement('a');
  a.href='/api/ws/raw?path='+encodeURIComponent(path);
  a.download=path.split('/').pop();
  document.body.appendChild(a);
  a.click();
  a.remove();
}

const ws_image_ext=new Set(['png','jpg','jpeg','gif','webp','bmp','svg']);
const ws_audio_ext=new Set(['wav','ogg','oga','mp3','m4a','aac','flac']);
const ws_text_ext=new Set(['html','js','css','txt','log','md','json','csv','xml','ini','cfg','conf','yaml','yml']);

function ws_file_ext(path){
  const n=path.split('/').pop();
  const i=n.lastIndexOf('.');
  return i>=0?n.slice(i+1).toLowerCase():'';
}

function ws_file_kind(path){
  const e=ws_file_ext(path);
  if(ws_image_ext.has(e))return'image';
  if(ws_audio_ext.has(e))return'audio';
  if(ws_text_ext.has(e))return'text';
  return null;
}

function ws_preview_close(){
  document.getElementById('wsPreviewModal').classList.remove('open');
  document.getElementById('ws-preview-body').innerHTML='';
}

function ws_view_file(path){
  const kind=ws_file_kind(path);
  const name=path.split('/').pop();
  const url='/api/ws/raw?view=1&path='+encodeURIComponent(path);
  const box=document.getElementById('ws-preview-body');
  if(kind==='image')
    box.innerHTML='<img src="'+url+'" alt="'+ws_esc(name)+'" style="max-width:100%;max-height:60vh;border-radius:8px;">';
  else
    box.innerHTML='<div style="width:100%;padding:10px 0;"><div style="text-align:center;margin-bottom:10px;"><svg class=i style="width:34px;height:34px;color:var(--fg-dim);"><use href=#i-music></use></svg></div><audio controls autoplay style="width:100%;" src="'+url+'"></audio></div>';
  document.getElementById('ws-preview-title').textContent=name;
  document.getElementById('ws-preview-dl').onclick=()=>ws_download(path);
  document.getElementById('wsPreviewModal').classList.add('open');
}

function ws_row_click(row){
  const path=row.dataset.path;
  if(row.dataset.dir){
    ws.expanded[path]=ws.expanded[path]===false;
    ws.sel_dir=path;
    ws_render_tree();
    return;
  }
  const i=path.lastIndexOf('/');
  ws.sel_dir=i>=0?path.substring(0,i):'';
  const kind=ws_file_kind(path);
  if(kind==='image'||kind==='audio'){ws_view_file(path);}
  else if(kind==='text'||row.dataset.lua==='1'){ws_open_file(path);}
  else{ws_download(path);}
  if(window.innerWidth<=860)document.getElementById('ws-side').classList.remove('show');
}

let ws_open_seq=0;
const ws_open_pending=new Map();
async function ws_open_file(path){
  const seq=++ws_open_seq;
  if(!ws.buf[path]){
    let request=ws_open_pending.get(path);
    if(!request){
      request=ws_api('/api/ws/file?path='+encodeURIComponent(path));
      ws_open_pending.set(path,request);
    }
    try{
      const data=await request;
      if(!ws.buf[path]){
        if(ws_open_pending.get(path)!==request)return;
        ws_open_pending.delete(path);
        if(!data||typeof data.content!=='string')throw new Error('Invalid file response');
        ws.buf[path]={text:data.content,dirty:false};
      }
    }catch(error){
      if(ws_open_pending.get(path)===request)ws_open_pending.delete(path);
      if(seq===ws_open_seq)ws_log('Open failed: '+error.message);
      return;
    }
  }
  if(!ws.open.includes(path))ws.open.push(path);
  if(seq===ws_open_seq){
    ws.active=path;
    document.getElementById('ws-side').classList.remove('show');
    ws_render_editor();
  }else ws_render_tabs();
  ws_render_tree();
}

function ws_confirm_navigation(event){event.preventDefault();event.returnValue='';}
function ws_render_tabs(){
  if(Object.values(ws.buf).some(buffer=>buffer.dirty))window.addEventListener('beforeunload',ws_confirm_navigation);
  else window.removeEventListener('beforeunload',ws_confirm_navigation);
  const el=document.getElementById('ws-tabs');
  let html='';
  for(const p of ws.open){
    const name=p.split('/').pop();
    const dirty=ws.buf[p]&&ws.buf[p].dirty;
    html+=`<div class="ws-tab${p===ws.active?' active':''}" data-path="${ws_esc(p)}" title="${ws_esc(p)}" onclick="ws_open_file(this.dataset.path)">`+
      `${ws_icon(p)}<span>${ws_esc(name)}</span>${dirty?'<span class="dirty"></span>':''}`+
      `<button class="ws-ibtn" title="Close" onclick="event.stopPropagation();ws_close_file(this.closest('.ws-tab').dataset.path)" aria-label="Close">${ws_action_icon('close','Close')}</button></div>`;
  }
  if(ws.active)html+=`<div class="ws-tab" style="margin-left:auto;border-right:none;" title="Run this file" onclick="ws_run(ws.active)"></div>`;
  el.innerHTML=html;
}

function ws_is_large_text(text){
  if(text.length>=ws_large_char_limit)return true;
  let lines=1;
  for(let i=0;i<text.length;i++)if(text.charCodeAt(i)===10&&++lines>=ws_large_line_limit)return true;
  return false;
}
function ws_set_large_mode(on){
  if(ws.large===on)return;
  ws.large=on;
  document.getElementById('ws-large-note').hidden=!on;
  if(on){++ac_seq;ac_close();}
}
function ws_render_editor(){
  const ed=document.getElementById('lua-editor');
  const empty=document.getElementById('ws-empty');
  ws_render_tabs();
  if(ws.active&&ws.buf[ws.active]){
    ed.disabled=false;
    ed.value=ws.buf[ws.active].text;
    empty.style.display='none';
  }else{
    ed.value='';
    ed.disabled=true;
    empty.style.display='flex';
  }
  ws_set_large_mode(ws_is_large_text(ed.value));
  lua_hl_sync();
}

async function ws_close_file(path){
  const b=ws.buf[path];
  if(b&&b.dirty){
    const r=await ws_dialog({title:'Unsaved changes',message:path+' has unsaved changes. Close it and discard them?',ok:'Discard',danger:true});
    if(!r.ok)return;
  }
  ws.open=ws.open.filter(p=>p!==path);
  delete ws.buf[path];
  if(ws.active===path)ws.active=ws.open.length?ws.open[ws.open.length-1]:null;
  ws_render_editor();
  ws_render_tree();
}

async function ws_save_file(path){
  const buffer=ws.buf[path];
  if(!buffer||!buffer.dirty)return true;
  const text=buffer.text;
  async function save(){
    if(ws.buf[path]!==buffer)return false;
    if(!buffer.dirty&&buffer.text===text)return true;
    try{
      const response=await ws_post('/api/ws/file',{path,content:text});
      if(!response||response.ok!==true)throw new Error('Invalid save response');
      if(ws.buf[path]!==buffer)return false;
      if(buffer.text!==text){
        ws_log('Save completed for an older revision ('+path+'); newer edits are unsaved.');
        return false;
      }
      buffer.dirty=false;
      ws_render_tabs();
      return true;
    }catch(error){ws_log('Save failed ('+path+'): '+error.message);return false;}
  }
  const task=buffer.save_pending?buffer.save_pending.then(save):save();
  buffer.save_pending=task;
  try{return await task;}
  finally{if(buffer.save_pending===task)delete buffer.save_pending;}
}

async function ws_save_all(){
  let ok=true;
  for(const p of Object.keys(ws.buf))if(!(await ws_save_file(p)))ok=false;
  return ok;
}

function ws_child_path(name){
  name=name.trim().replace(/\\/g,'/').replace(/^\/+/,'');
  return ws.sel_dir?ws.sel_dir+'/'+name:name;
}

async function ws_new_file(){
  const r=await ws_dialog({title:'New file',message:ws.sel_dir?'Folder: '+ws.sel_dir:'Folder: workspace root (any extension allowed)',input:'new_file.luab',ok:'Create'});
  if(!r.ok||!r.value.trim())return;
  let name=r.value.trim();
  if(!/\.[A-Za-z0-9]+$/.test(name))name+='.luab';
  const path=ws_child_path(name);
  if(ws.entries.some(e=>e.path===path)){ws_log('File already exists: '+path);return;}
  try{
    let d=await ws_post('/api/ws/file',{path:path,content:''});
    await ws_refresh();
    if(/\.luab?$/i.test(d.path))await ws_open_file(d.path);
  }catch(e){ws_log('Create failed: '+e.message);}
}

async function ws_new_folder(){
  const r=await ws_dialog({title:'New folder',message:ws.sel_dir?'Folder: '+ws.sel_dir:'Folder: workspace root',input:'folder',ok:'Create'});
  if(!r.ok||!r.value.trim())return;
  try{
    let d=await ws_post('/api/ws/mkdir',{path:ws_child_path(r.value)});
    ws.expanded[d.path]=true;
    await ws_refresh();
  }catch(e){ws_log('Create failed: '+e.message);}
}

function ws_upload_click(){
  document.getElementById('ws-upload-input').click();
}

async function ws_send(path,file){
  if(ws.buf[path]?.dirty)throw Error('Save changes first: '+path);
  if(ws.entries.some(e=>e.path===path)&&!confirm('Replace '+path+'?'))return false;
  const id=Array.from(crypto.getRandomValues(new Uint8Array(16)),b=>b.toString(16).padStart(2,'0')).join('');
  const url='/api/ws/chunk?'+new URLSearchParams({path,id});
  const step=524288;
  try{
    for(let i=0;i<file.size||i===0;i+=step){
      const response=await fetch(url+'&offset='+i+(i+step>=file.size?'&last=1':''),{method:'POST',body:file.slice(i,i+step)});
      const reply=await response.json();
      if(!response.ok||reply.error)throw Error(reply.error||response.status);
    }
    if(ws.buf[path]){ws.open=ws.open.filter(x=>x!==path);delete ws.buf[path];if(ws.active===path)ws.active=null;ws_render_editor();}
    ws_log('Uploaded '+path+' ('+file.size+' bytes)');
    return true;
  }catch(e){await fetch(url+'&abort=1',{method:'POST'}).catch(()=>{});throw e;}
}
async function ws_svg(path,file){
  if(!file)file=await fetch('/api/ws/raw?path='+encodeURIComponent(path)).then(r=>r.blob());
  const img=new Image(), url=URL.createObjectURL(new Blob([file],{type:'image/svg+xml'}));
  try{
    img.src=url;await img.decode();
    const canvas=document.createElement('canvas'),scale=512/Math.max(1,img.naturalWidth,img.naturalHeight);
    canvas.width=Math.max(1,Math.round(img.naturalWidth*scale));
    canvas.height=Math.max(1,Math.round(img.naturalHeight*scale));
    canvas.getContext('2d').drawImage(img,0,0,canvas.width,canvas.height);
    const png=await new Promise(resolve=>canvas.toBlob(resolve,'image/png'));
    if(!png)throw Error('SVG conversion failed');
    await ws_send(path+'.png',png);
  }finally{URL.revokeObjectURL(url);}
}
async function ws_files(files,folder){
  for(const file of files){
    const path=(folder?folder+'/':'')+(file.webkitRelativePath||file.name);
    try{if(await ws_send(path,file)&&ws_file_ext(path)==='svg')await ws_svg(path,file);}
    catch(e){ws_log(path+' '+e.message);}
  }
  if(folder)ws.expanded[folder]=true;
  await ws_refresh();
}
function ws_upload_selected(inp){
  const files=Array.from(inp.files);inp.value='';return ws_files(files,ws.sel_dir);
}
for(const id of ['ws-tree','ws-folder']){
  const tree=document.getElementById(id);
  tree.ondragstart=e=>{const row=e.target.closest('.ws-row');if(row)e.dataTransfer.setData('application/x-bnm',row.dataset.path);};
  tree.ondragover=e=>e.preventDefault();
  tree.ondrop=async e=>{
    e.preventDefault();
    const row=e.target.closest('.ws-row');
    const folder=row?(row.dataset.dir?row.dataset.path:row.dataset.path.split('/').slice(0,-1).join('/')):'';
    if(e.dataTransfer.files.length)return ws_files(Array.from(e.dataTransfer.files),folder);
    const from=e.dataTransfer.getData('application/x-bnm');
    if(!from||folder===from||folder.startsWith(from+'/'))return;
    const to=(folder?folder+'/':'')+from.split('/').pop();
    if(from===to)return;
    try{await ws_post('/api/ws/rename',{from,to});await ws_move_png(from,to);ws_remap(from,to);ws.expanded[folder]=true;await ws_refresh();ws_render_editor();}
    catch(err){ws_log(err.message);}
  };
}

async function ws_move_png(from,to){
  if(ws_file_ext(from)!=='svg'||ws_file_ext(to)!=='svg'||!ws.entries.some(e=>e.path===from+'.png'))return;
  try{await ws_post('/api/ws/rename',{from:from+'.png',to:to+'.png'});ws_remap(from+'.png',to+'.png');}
  catch(e){ws_log('SVG moved. Rebuild PNG for '+to+': '+e.message);}
}
function ws_remap(from,to){
  const map=p=>p===from?to:(p.startsWith(from+'/')?to+p.substring(from.length):p);
  const nb=Object.create(null);
  for(const p of Object.keys(ws.buf))nb[map(p)]=ws.buf[p];
  ws.buf=nb;
  ws.expanded=Object.fromEntries(Object.entries(ws.expanded).map(([k,v])=>[map(k),v]));
  ws.open=ws.open.map(map);
  for(const path of ws_open_pending.keys())if(map(path)!==path)ws_open_pending.delete(path);
  if(ws.active)ws.active=map(ws.active);
  if(ws.sel_dir)ws.sel_dir=map(ws.sel_dir);
}

async function ws_rename(path){
  const r=await ws_dialog({title:'Move or rename',message:'Enter the full destination path, including the file or folder name',input:path,ok:'Move'});
  if(!r.ok||!r.value.trim()||r.value.trim()===path)return;
  let target=r.value.trim();
  try{
    let d=await ws_post('/api/ws/rename',{from:path,to:target});
    await ws_move_png(path,d.path);
    ws_remap(path,d.path);
    await ws_refresh();
    ws_render_editor();
  }catch(e){ws_log('Rename failed: '+e.message);}
}

async function ws_delete(path,is_dir){
  const r=await ws_dialog({title:'Delete',message:(is_dir?'Delete folder ':'Delete file ')+path+(is_dir?' and everything inside it?':'?'),ok:'Delete',danger:true});
  if(!r.ok)return;
  try{
    await ws_post('/api/ws/delete',{path:path});
    const gone=p=>p===path||p.startsWith(path+'/');
    ws.open=ws.open.filter(p=>!gone(p));
    for(const p of Object.keys(ws.buf))if(gone(p))delete ws.buf[p];
    for(const p of ws_open_pending.keys())if(gone(p))ws_open_pending.delete(p);
    if(ws.active&&gone(ws.active))ws.active=ws.open.length?ws.open[ws.open.length-1]:null;
    if(gone(ws.sel_dir))ws.sel_dir='';
    await ws_refresh();
    ws_render_editor();
  }catch(e){ws_log('Delete failed: '+e.message);}
}

let ws_run_main=true;
async function ws_run(path){
  path=path||ws.active||'main.lua';
  if(!/\.luab?$/i.test(path)){ws_log('Run skipped: select a .lua or .luab file.');return;}
  if(!(await ws_save_all()))return;
  ws_log('> Running '+path+(ws_run_main?' (main thread)':''));
  try{
    let d=await ws_post('/api/ws/run',{path:path,main:ws_run_main});
    if(d.output)ws_log(d.output);
  }catch(e){ws_log('Error: '+e.message);}
}

async function ws_reset_after_replace(){
  ++ws_open_seq;
  ws_open_pending.clear();
  ws.open=[];ws.buf=Object.create(null);ws.active=null;ws.sel_dir='';ws.expanded={};
  await ws_refresh();
  if(ws.entries.some(e=>!e.dir&&e.path==='main.lua'))await ws_open_file('main.lua');
  else ws_render_editor();
}

const ws_replace_warning='This replaces everything in the current workspace. All existing .lua files will be deleted and cannot be restored. Save your work first (Save On Device or Export ZIP) before continuing.';

async function ws_import_click(){
  const r=await ws_dialog({title:'Import ZIP',message:ws_replace_warning,ok:'OK, import',danger:true});
  if(!r.ok)return;
  document.getElementById('ws-file-input').click();
}

async function ws_import_selected(inp){
  const f=inp.files&&inp.files[0];
  inp.value='';
  if(!f)return;
  try{
    const buf=await f.arrayBuffer();
    let d=await ws_api('/api/ws/import',{method:'POST',headers:{'Content-Type':'application/octet-stream'},body:buf});
    ws_log('> Imported '+d.imported+' file(s) from '+f.name+(d.skipped?' ('+d.skipped+' skipped)':''));
    await ws_reset_after_replace();
  }catch(e){ws_log('Import failed: '+e.message);}
}

async function ws_export(){
  if(!(await ws_save_all()))return;
  const a=document.createElement('a');
  a.href='/api/ws/export';
  a.download='workspace.zip';
  document.body.appendChild(a);
  a.click();
  a.remove();
}

async function ws_save_device(){
  if(!(await ws_save_all()))return;
  const r=await ws_dialog({title:'Save On Device',message:'The workspace is saved as a ZIP in the app storage on this device. Name:',input:ws.zip_name,ok:'Save'});
  if(!r.ok||!r.value.trim())return;
  try{
    let name=r.value.trim();
    let list=await ws_api('/api/ws/zips');
    const full=/\.zip$/i.test(name)?name:name+'.zip';
    if((list.zips||[]).some(z=>z.name===full)){
      const o=await ws_dialog({title:'Overwrite?',message:full+' already exists on this device. Replace it?',ok:'Replace',danger:true});
      if(!o.ok)return;
    }
    let d=await ws_post('/api/ws/save_zip',{name:name});
    ws.zip_name=d.name.replace(/\.zip$/i,'');
    ws_log('> Saved on device: '+d.name);
    await ws_refresh_zips();
  }catch(e){ws_log('Save failed: '+e.message);}
}

function ws_format_size(n){
  if(n<1024)return n+' B';
  if(n<1048576)return (n/1024).toFixed(1)+' KB';
  return (n/1048576).toFixed(1)+' MB';
}

async function ws_refresh_zips(){
  const el=document.getElementById('ws-zip-list');
  try{
    if(!ws.info)ws.info=await ws_api('/api/ws/info');
    let d=await ws_api('/api/ws/zips');
    let html='';
    for(const z of d.zips||[]){
      const when=new Date(z.mtime*1000).toLocaleString();
      const badge=z.global?' <span style="color:var(--acc2);font-size:12px;">[shared]</span>':'';
      html+=`<div class="ws-zip-row" data-name="${ws_esc(z.name)}"><div class="ws-zip-name">${ws_icon(z.name)}${ws_esc(z.name)}${badge}</div>`+
        `<div class="ws-zip-meta">${ws_format_size(z.size)} - ${ws_esc(when)}</div>`+
        `<div class="ws-zip-btns">`+
        `<button class="btn btn-grn" onclick="ws_load_device_zip(this.closest('.ws-zip-row').dataset.name)"> Load</button>`+
        `<button class="btn" onclick="ws_download_device_zip(this.closest('.ws-zip-row').dataset.name)">Download</button>`+
        `<button class="btn btn-red" onclick="ws_delete_device_zip(this.closest('.ws-zip-row').dataset.name)">Remove</button>`+
        `</div></div>`;
    }
    el.innerHTML=html||'<div class="ws-hint">No ZIP files saved on this device yet. Use Save On Device to create one.</div>';
    let text='Folder: '+ws.info.zips+(ws.info.zips_global?'  (shared by every game on this device, ZIP files copied here appear in the list)':'  (saving here; /sdcard was not writable)');
    const read=(ws.info.zips_read||[]).filter(p=>p!==ws.info.zips);
    if(read.length)text+='  |  Also fetching from: '+read.join(' , ');
    document.getElementById('ws-zip-path').textContent=text;
  }catch(e){el.innerHTML='<div class="ws-hint">'+ws_esc(e.message)+'</div>';}
}

async function ws_load_device_zip(name){
  const r=await ws_dialog({title:'Load '+name,message:ws_replace_warning,ok:'OK, load',danger:true});
  if(!r.ok)return;
  try{
    let d=await ws_post('/api/ws/load_zip',{name:name});
    ws_log('> Loaded '+d.imported+' file(s) from '+name+(d.skipped?' ('+d.skipped+' skipped)':''));
    await ws_reset_after_replace();
    ws_side_tab('files');
  }catch(e){ws_log('Load failed: '+e.message);}
}

function ws_download_device_zip(name){
  const a=document.createElement('a');
  a.href='/api/ws/zip?name='+encodeURIComponent(name);
  a.download=name;
  document.body.appendChild(a);
  a.click();
  a.remove();
}

async function ws_delete_device_zip(name){
  const r=await ws_dialog({title:'Delete ZIP',message:'Delete '+name+' from this device?',ok:'Delete',danger:true});
  if(!r.ok)return;
  try{
    await ws_post('/api/ws/delete_zip',{name:name});
    await ws_refresh_zips();
  }catch(e){ws_log('Delete failed: '+e.message);}
}

(function(){
  const ed=document.getElementById('lua-editor');
  ed.addEventListener('input',()=>{
    if(!ws.active||!ws.buf[ws.active])return;
    const b=ws.buf[ws.active];
    const was=b.dirty;
    b.text=ed.value;
    b.dirty=true;
    ws_set_large_mode(ws_is_large_text(b.text));
    if(!was)ws_render_tabs();
  });
  ed.addEventListener('keydown',e=>{
    if(e.isComposing||e.keyCode===229)return;
    if(e.key==='Tab'){
      e.preventDefault();
      const s=ed.selectionStart,t=ed.selectionEnd;
      lua_editor_insert(ed,'  ',s,t);
    }
    if((e.ctrlKey||e.metaKey)&&e.key.toLowerCase()==='s'){
      e.preventDefault();
      if(ws.active)ws_save_file(ws.active);
    }
    if(e.ctrlKey&&e.key==='Enter'){
      e.preventDefault();
      ws_run();
    }
  });
})();

let ftrack_items=[];
let ftrack_timer=null,ftrack_loading=false,ftrack_revision=0,ftrack_snapshot='',ftrack_clear_pending=false;

function ftrack_on_show(){
  ftrack_poll();
  if(!ftrack_timer)ftrack_timer=setInterval(ftrack_tick,1000);
}

async function ftrack_tick(){
  if(!document.getElementById('pnl-ftrack').classList.contains('active')){clearInterval(ftrack_timer);ftrack_timer=null;return;}
  await ftrack_poll();
}

async function ftrack_poll(){
  if(ftrack_loading||document.hidden)return;
  ftrack_loading=true;
  const revision=ftrack_revision;
  const status=document.getElementById('ftrack-status');
  const controller=new AbortController();
  const timeout=setTimeout(()=>controller.abort(),6000);
  try{
    const response=await fetch('/api/freeze/tracker',{cache:'no-store',signal:controller.signal});
    const data=await response.json();
    if(revision!==ftrack_revision)return;
    if(response.ok===false||!Array.isArray(data.items))throw Error('Tracker unavailable');
    const snapshot=JSON.stringify(data.items);
    const total=data.items.reduce((sum,item)=>sum+item.count,0);
    const label=`${data.frozen?'Freeze ON':'Freeze OFF'} | ${data.items.length} unique callers | ${total} blocked`;
    if(status.textContent!==label)status.textContent=label;
    if(snapshot!==ftrack_snapshot){
      ftrack_snapshot=snapshot;
      ftrack_items=data.items.slice().sort((a,b)=>b.count-a.count);
      ftrack_render();
    }
  }catch(error){if(revision===ftrack_revision)status.textContent='Tracker unavailable · showing last received rows';}
  finally{clearTimeout(timeout);ftrack_loading=false;}
}

function ftrack_render(){
  let q=(document.getElementById('ftrack-filter').value||'').toLowerCase();
  let list=q?ftrack_items.filter(x=>(x.caller+' '+x.action+' '+(x.target||'')).toLowerCase().includes(q)):ftrack_items;
  let out=document.getElementById('ftrack-list');
  if(!list.length){
    const empty=q&&ftrack_items.length?'No matching blocked attempts':'No blocked attempts recorded yet';
    out.innerHTML='<div style="padding:30px;text-align:center;color:var(--fg-dim);">'+empty+'</div>';
    return;
  }
  append_batches(out,list,items=>out.insertAdjacentHTML('beforeend',items.map(x=>{
    let badge=x.in_scene?'<span style="color:#4ec9b0;font-size:12px;margin-left:6px;">[SCENE]</span>':'<span style="color:var(--fg-dim);font-size:12px;margin-left:6px;">[OFF-SCENE]</span>';
    let tgt=x.target&&x.target!=='none'?`<div style="color:var(--fg-dim);font-size:12px;margin-top:2px;">Target: ${esc(x.target)}</div>`:'';
    return `<div class="calls-row" style="align-items:flex-start;"><span class="cr-t" style="color:var(--str);font-weight:700;">x${x.count}</span><div style="flex:1;"><span class="cr-c">${esc(x.caller)}</span> <span style="color:var(--fg-dim)">-&gt;</span> <span class="cr-f">${esc(x.action)}</span>${badge}${tgt}</div></div>`;
  }).join('')));
}

async function ftrack_clear(){
  if(ftrack_clear_pending)return;
  ftrack_clear_pending=true;
  const button=document.getElementById('ftrack-clear');
  const status=document.getElementById('ftrack-status');
  button.disabled=true;
  try{
    const response=await fetch('/api/freeze/tracker/clear',{method:'POST'});
    const data=await response.json();
    if(!response.ok||!data.ok)throw Error(data.error||'Request failed');
    ++ftrack_revision;
    ftrack_snapshot='';
    ftrack_items=[];
    ftrack_render();
    status.textContent='Tracker history cleared';
    ftrack_poll();
  }catch(error){
    status.textContent='Could not clear tracker · showing last received rows';
  }finally{ftrack_clear_pending=false;button.disabled=false;}
}

function inspector_icon(key){
  return `<i class="dn_icon dn_${key==='property'?'prop':key}" aria-hidden="true"></i>`;
}
function ic(n){
  if(n==='chevron-right')return '▶︎';
  return inspector_icon(({'external-link':'external',eye:'preview','eye-off':'hidden','gamepad-2':'gamepad','mouse-pointer-click':'mouse','refresh-cw':'refresh'})[n]||n);
}

let mgr_request=null,mgr_action=null,mgr_manual_output=false,mgr_unsaved_options=false;
const mgr_el=id=>document.getElementById('mgr-'+id);
function mgr_fmt_held(seconds){
  if(typeof seconds!=='number'||!Number.isFinite(seconds)||seconds<0)return '-';
  const rounded=Math.round(seconds);
  return rounded<90?rounded+' s':Math.floor(rounded/60)+' m '+rounded%60+' s';
}
function mgr_on_show(){return mgr_refresh();}
async function mgr_refresh(after_write=false){
  if(mgr_action)return;
  if(mgr_request){
    if(after_write)mgr_request.abort();
    else return;
  }
  const controller=new AbortController();
  mgr_request=controller;
  const timeout=setTimeout(()=>controller.abort(),6000);
  const is_current=()=>mgr_request===controller;
  const banner=document.getElementById('boot-banner');
  try{
    const response=await fetch('/api/manager',{signal:controller.signal,cache:'no-store'});
    const data=await response.json();
    if(!is_current())return;
    if(response.ok===false||!data||typeof data!=='object'||data.error)throw Error(data?.error||'Invalid status');
    mgr_el('connection').textContent='';
    banner.removeAttribute('data-stale');
    const holding=data.holding,armed=data.hold;
    if(holding){banner.style.display='flex';document.getElementById('boot-banner-t').textContent=mgr_fmt_held(data.holding_for);}
    else banner.style.display='none';
    if(!document.getElementById('pnl-mgr').classList.contains('active'))return;
    const badge=mgr_el('state');
    badge.textContent=holding?('FROZEN '+mgr_fmt_held(data.holding_for)):(armed?'Armed for next launch':'Idle');
    badge.style.color=holding?'var(--mth)':(armed?'var(--str)':'var(--fg-dim)');
    mgr_el('resume').style.display=holding?'inline-flex':'none';
    if(!mgr_unsaved_options){
      mgr_el('hold').checked=!!armed;
      if(document.activeElement!==mgr_el('timeout'))mgr_el('timeout').value=data.hold_timeout??0;
      mgr_el('autolua').checked=!!data.auto_lua;
      if(document.activeElement!==mgr_el('autopath'))mgr_el('autopath').value=data.auto_lua_path||'main.lua';
    }
    mgr_el('boots').textContent=data.boot_count??'-';
    mgr_el('resumed').textContent=data.resumed??'-';
    mgr_el('lasthold').textContent=data.last_hold_seconds>0?mgr_fmt_held(data.last_hold_seconds):'-';
    mgr_el('config').textContent=data.config||'-';
    if(!mgr_manual_output)mgr_el('output').textContent=data.last_output||'-';
  }catch(error){
    if(!is_current())return;
    mgr_el('connection').textContent='Status unavailable · showing last known state';
    if(banner.style.display==='flex'&&!banner.hasAttribute('data-stale')){
      banner.setAttribute('data-stale','');
      document.getElementById('boot-banner-t').textContent+=' · status unavailable';
    }
  }finally{
    clearTimeout(timeout);
    if(is_current())mgr_request=null;
  }
}
async function mgr_submit(action,url,body){
  if(mgr_action)return null;
  const labels={save:['Sending options…','Options accepted'],resume:['Requesting resume…','Resume requested'],
                run:['Running test…','Test run finished']};
  const controls=['hold','timeout','autolua','autopath','resume','banner-resume','run'].map(mgr_el);
  const controller=new AbortController();
  mgr_action=action;
  if(mgr_request){mgr_request.abort();mgr_request=null;}
  const timeout=setTimeout(()=>controller.abort(),action==='run'?60000:12000);
  for(const control of controls)control.disabled=true;
  const feedback=mgr_el('feedback');
  feedback.textContent=labels[action][0];
  try{
    const options={method:'POST',signal:controller.signal};
    if(body){options.headers={'Content-Type':'application/json'};options.body=JSON.stringify(body);}
    const response=await fetch(url,options),data=await response.json();
    if(response.ok===false||!data?.ok)throw Error(data?.error||'Request rejected');
    feedback.textContent=labels[action][1];
    if(action==='save')mgr_unsaved_options=false;
    if(action==='run'){
      mgr_manual_output=true;
      mgr_el('output-title').textContent='Last test run from this browser';
      mgr_el('output').textContent=typeof data.output==='string'&&data.output.length?data.output:'(No output)';
    }
    return data;
  }catch(error){
    feedback.textContent=controller.signal.aborted?'No reply. Check the game state before retrying.':
                         ({save:'Options not confirmed',resume:'Resume failed',run:'Test run failed'}[action])+': '+error.message;
    return null;
  }finally{
    clearTimeout(timeout);
    mgr_action=null;
    for(const control of controls)control.disabled=false;
  }
}
async function mgr_save(){
  if(mgr_action)return;
  mgr_unsaved_options=true;
  const raw=mgr_el('timeout').value;
  const hold_timeout=Number(raw);
  if(!raw.trim()||!Number.isInteger(hold_timeout)||hold_timeout<0||hold_timeout>2147483647){
    mgr_el('feedback').textContent='Enter a whole number of seconds between 0 and 2147483647.';
    return;
  }
  const body={hold:mgr_el('hold').checked,auto_lua:mgr_el('autolua').checked,
              auto_lua_path:mgr_el('autopath').value.trim()||'main.lua',hold_timeout};
  if(await mgr_submit('save','/api/manager',body))await mgr_refresh(true);
}
async function mgr_resume(){
  if(await mgr_submit('resume','/api/manager/resume'))await mgr_refresh(true);
}
async function mgr_run_auto(){
  if(await mgr_submit('run','/api/manager/run_auto_lua'))await mgr_refresh(true);
}
setInterval(()=>{if(!document.hidden)mgr_refresh();},2000);


function side_tab(id){
  document.querySelectorAll('.side-tab').forEach(t=>t.classList.toggle('active',t.dataset.t===id));
  document.querySelectorAll('.side-pane').forEach(p=>p.classList.toggle('active',p.id==='side-'+id));
  if(id==='search')document.getElementById('msearch-q').focus();
}

const assembly_icons={"assembly":["#c9a1f2","assembly"],"namespace":["#dedede","namespace"],"class":["#62d1b3","component"],"struct":["#83c8eb","struct"],"enum":["#eebb72","enum"],"interface":["#9ccfff","interface"],"method":["#bc97ef","method"],"field":["#85b9eb","field"],"property":["#edc276","prop"],"event":["#ffda67","event"]};
let assembly_rows=[],assembly_roots=[],assembly_selection=null,tree_revision=0;
const tree_height=24;
function rebuild_assemblies(){
  assembly_rows=[];
  function append(node){
    assembly_rows.push(node);
    if(node.open&&node.children)node.children.forEach(append);
  }
  assembly_roots.forEach(append);
  paint_assemblies();
}
function paint_assemblies(){
  const root=document.getElementById('tree-root');
  const first=Math.max(0,Math.floor(root.scrollTop/tree_height)-4);
  const end=Math.min(assembly_rows.length,first+Math.ceil(root.clientHeight/tree_height)+9);
  const layer=document.createElement('div');
  layer.style.cssText='position:relative;height:'+assembly_rows.length*tree_height+'px';
  for(let i=first;i<end;i++){
    const node=assembly_rows[i], row=document.createElement('button');
    const [color,icon]=assembly_icons[node.kind];
    row.className='tree-nc'+(assembly_selection===node?' active':'');
    row.style.cssText='position:absolute;width:100%;border:0;text-align:left;font:13px monospace;top:'+i*tree_height+'px;height:'+tree_height+'px;padding-left:'+(4+node.depth*16)+'px';
    row.title=node.error||node.label;
    if(node.depth<3)row.setAttribute('aria-expanded',String(!!node.open));
    row.innerHTML='<span style="width:16px;flex:none">'+(node.busy?'…':node.error?'!':node.depth===3?'':node.open?'▾':'▸')+'</span><i class="dn_icon dn_'+icon+'" aria-hidden="true"></i>';
    const label=document.createElement('span');
    label.style.color=node.depth===1?'#eccc70':node.kind==='method'?'#efa657':color;
    label.textContent=node.label;
    row.append(label);
    row.onclick=()=>open_assembly_row(node);
    layer.append(row);
  }
  root.replaceChildren(layer);
}
function namespace_rows(asm,list,open){
  const groups=new Map();
  for(const item of list){
    if(!item||typeof item.name!=='string')continue;
    const ns=item.ns||'';
    if(!groups.has(ns))groups.set(ns,[]);
    const kind=['enum','interface','struct'].includes(item.t)?item.t:'class';
    groups.get(ns).push({asm,ns,kind,label:item.name,depth:2});
  }
  return [...groups.keys()].sort().map(ns=>{
    const children=groups.get(ns).sort((a,b)=>a.label.localeCompare(b.label));
    return {kind:'namespace',depth:1,label:(ns||'(global)')+'  '+children.length,children,open};
  });
}
function member_rows(owner,data){
  const result=[];
  for(const [key,kind] of [['fields','field'],['props','property'],['methods','method'],['events','event']]){
    for(const entry of data[key]||[]){
      const suffix=kind==='method'?'('+(entry.params||[]).map(p=>p.t).join(', ')+')':'';
      const type=entry.ret||entry.type;
      result.push({kind,depth:3,owner,index:result.length,label:entry.name+suffix+(type?' : '+type:'')});
    }
  }
  return result;
}
async function open_assembly_row(node){
  if(node.busy)return;
  const revision=tree_revision;
  assembly_selection=node;
  node.error='';
  if(node.depth===3){
    paint_assemblies();
    const owner=node.owner;
    return load_cls(null,owner.asm,owner.ns,owner.label,true,node.index);
  }
  node.open=!node.open;
  if(!node.open||node.children)return rebuild_assemblies();
  node.busy=true;
  paint_assemblies();
  try{
    if(node.depth===0){
      const response=await fetch('/api/classes?a='+encodeURIComponent(node.label));
      const data=await response.json();
      if(!response.ok||!Array.isArray(data))throw Error('Classes unavailable');
      node.children=namespace_rows(node.label,data,data.length<300);
    }else{
      const data=await load_cls(null,node.asm,node.ns,node.label);
      if(!data){node.open=false;return;}
      node.children=member_rows(node,data);
    }
  }catch(error){node.error=error.message;node.open=false;}
  finally{
    node.busy=false;
    if(revision===tree_revision)rebuild_assemblies();
  }
}
async function init(){
  if(window.asm_list)return;
  const root=document.getElementById('tree-root');
  try{
    const response=await fetch('/api/assemblies');
    const list=await response.json();
    if(!Array.isArray(list))throw Error();
    window.asm_list=list;
    root.onscroll=paint_assemblies;
    new ResizeObserver(()=>{if(assembly_rows.length)paint_assemblies();}).observe(root);
    await tree_filter_apply();
  }catch(error){root.textContent='Assemblies unavailable. Reload after startup.';}
}
async function class_page_search(params,limit){
  const items=[];
  let cursor='0';
  while(cursor&&items.length<limit){
    const args=new URLSearchParams({...params,cursor,limit:Math.min(500,limit-items.length)});
    const page=await fetch('/api/allclasses?'+args).then(r=>r.json());
    if(!Array.isArray(page.items))throw Error(page.error||'Class page unavailable');
    items.push(...page.items);
    if(cursor===page.next_cursor)throw Error('Class indexing has paused. Retry after startup.');
    cursor=page.next_cursor;
  }
  return items;
}

let tree_timer=null;
function tree_filter_input(){clearTimeout(tree_timer);tree_timer=setTimeout(tree_filter_apply,140);}

async function tree_filter_apply(){
  const revision=++tree_revision;
  const root=document.getElementById('tree-root'),input=document.getElementById('tree-q');
  const q=input.value.trim();
  root.scrollTop=0;
  assembly_selection=null;
  assembly_rows=[];
  root.textContent=q?'Searching…':'';
  if(!q){
    assembly_roots=(window.asm_list||[]).map(label=>({label,kind:'assembly',depth:0}));
    return rebuild_assemblies();
  }
  try{
    const hits=await class_page_search({path:q},3000);
    if(revision!==tree_revision||q!==input.value.trim())return;
    const groups=new Map();
    for(const item of hits){
      if(!groups.has(item.a))groups.set(item.a,[]);
      groups.get(item.a).push(item);
    }
    assembly_roots=[...groups].map(([label,list])=>({label,kind:'assembly',depth:0,open:true,children:namespace_rows(label,list,true)}));
    rebuild_assemblies();
    if(!hits.length)root.textContent='No matching types';
  }catch(error){if(revision===tree_revision)root.textContent=error.message;}
}

const ms={kinds:{class:true,method:true,field:true,property:true},hits:[],seq:0,timer:null};

function ms_chip(k){
  ms.kinds[k]=!ms.kinds[k];
  document.getElementById('chip-'+k).classList.toggle('on',ms.kinds[k]);
  ms_input();
}

function ms_input(){clearTimeout(ms.timer);ms.timer=setTimeout(ms_run,220);}

async function ms_run(){
  let q=document.getElementById('msearch-q').value.trim();
  let path=document.getElementById('msearch-path').value.trim();
  let st=document.getElementById('msearch-status'),list=document.getElementById('msearch-list');
  if(!q&&!path){++ms.seq;st.textContent='';list.innerHTML='';ms.hits=[];return;}
  let kinds=Object.keys(ms.kinds).filter(k=>ms.kinds[k]).join(',');
  if(!kinds){st.textContent='Pick at least one kind';return;}
  let my=++ms.seq;
  st.textContent='Searching...';
  const d={r:[],scanned:0};
  let cursor='0';
  for(let page=0;page<100&&cursor&&d.r.length<500;page++){
    const result=await fetch('/api/search?'+new URLSearchParams({q,path,kinds,cursor,limit:500-d.r.length})).then(r=>r.json()).catch(()=>null);
    if(my!==ms.seq)return;
    if(!result?.r){st.textContent='Search failed. Retry after startup.';return;}
    d.r.push(...result.r);
    d.scanned+=result.scanned;
    st.textContent='Scanned '+d.scanned+' classes';
    cursor=result.next_cursor;
  }
  d.truncated=!!cursor;
  ms.hits=d.r;
  st.textContent=`${d.r.length}${d.truncated?'+':''} results in ${d.scanned} classes`;
  list.innerHTML=d.r.map((h,i)=>{
    let sig=h.k==='method'?`(${esc(h.p||'')}) : ${esc(h.t)}`:(h.k==='class'?esc(h.t):': '+esc(h.t));
    let full=(h.ns?h.ns+'.':'')+h.c;
    return `<div class="sr-row" onclick="ms_open(${i})" title="${esc(h.a+'/'+full+(h.k==='class'?'':'.'+h.n))}"><span class="sr-k ${h.k}"></span><span class="sr-n">${esc(h.n)}</span><span class="sr-t">${sig}</span>${h.k==='method'?native_button(h.addr):''}<span class="sr-c">${h.k==='class'?esc(h.ns||h.a):esc(h.c)}</span></div>`;
  }).join('');
}

function ms_open(i){
  let h=ms.hits[i];if(!h)return;
  toggle_sidebar(false);
  if(h.k==='class'){load_cls(null,h.a,h.ns||'',h.c);return;}
  open_member(h.a,h.ns||'',h.c,h.n);
}

function open_member(asm,ns,cls,member){
  cur_asm=asm;cur_ns=ns;cur_cls=cls;
  document.getElementById('ctrl-addr').value='0x0';
  document.getElementById('ctrl-asm').value=asm;
  document.getElementById('ctrl-ns').value=ns;
  document.getElementById('ctrl-cls').value=cls;
  document.getElementById('ctrl-static').checked=true;
  document.getElementById('ctrl-addr').disabled=true;
  insp.filter=member||'';
  switch_tab('ctrl');
  load_controller();
}

function code_hl_type(t){return `<span class="c-ty">${esc(t)}</span>`;}

async function fieldSignature(field){
  const panel=document.getElementById('field-signature');
  panel.hidden=false;
  panel.textContent='Loading instances…';
  const ns=cur_ns, cls=cur_cls;
  try {
    const data=await fetch('/api/instances?'+new URLSearchParams({a:cur_asm,ns,n:cls})).then(r=>r.json());
    if(!data.instances?.length)throw Error(data.error||'No active instances');
    const select=document.createElement('select'), fields=document.createElement('div');
    for(const i of data.instances)select.add(new Option(i.name+' · 0x'+i.addr,i.addr));
    panel.textContent='Choose an instance for a numeric value signature ';
    panel.append(select,fields);
    select.onchange=async()=>{
      const addr=select.value;
      fields.textContent='Reading fields…';
      try{
        const d=await fetch('/api/object/info?numeric=1&addr='+encodeURIComponent(addr)).then(r=>r.json());
        if(select.value!==addr)return;
        if(!d.ok)throw Error(d.error||'Instance unavailable');
        fields.textContent='';
        for(const f of d.fields){
          if(field && (f.name!==field.name||f.offset!==Number(field.off)))continue;
          const text=f.hex.match(/../g).join(' '), row=document.createElement('div');
          row.textContent=f.decl+'.'+f.name+' = '+f.val+' · '+text+' ';
          const copy=document.createElement('button'), send=document.createElement('button');
          copy.className=send.className='btn btn-sm';
          copy.textContent='Copy';
          copy.onclick=async()=>{try{await navigator.clipboard.writeText(text);copy.textContent='Copied'}catch{manual_copy('Copy signature',text)}};
          send.textContent='Send to scanner';
          send.onclick=()=>{scanEl('mode').value='bytes';scanEl('value').value=text;switch_tab('scanner');};
          row.append(copy,send);fields.append(row);
        }
        if(!fields.childElementCount)fields.textContent='No readable numeric field in this snapshot.';
      }catch(err){if(select.value===addr)fields.textContent=err.message}
    };
    select.onchange();
  }catch(err){panel.textContent=err.message}
}

function format_code(d,first=true,last=true){
  let ns=d.ns||'',name=d.name||'',parent=d.parent||'';
  let t=d.type||'class';
  let ind=ns?'    ':'';
  let lines=[];
  if(first&&ns)lines.push(`<span class="c-kw">namespace</span> <span class="c-ty">${esc(ns)}</span> {`);
  let decl=`${ind}<span class="c-kw">public ${d.static?'static ':''}${esc(t)}</span> <span class="c-ty">${esc(name)}</span>`;
  if(parent&&parent!=='Object'&&parent!=='ValueType')decl+=` <span class="c-op">:</span> <span class="c-ty">${esc(parent)}</span>`;
  if(first)lines.push(decl+' {');
  if((d.fields||[]).length)lines.push(`${ind}    <span class="c-cm">// fields</span>`);
  for(const [index,f] of (d.fields||[]).entries()){
    let st=f.s?' <span class="c-kw">static</span>':'';
    lines.push(`${ind}    <span class="c-kw">public</span>${st} ${code_hl_type(f.type)} <span class="k-field">${esc(f.name)}</span>; ${f.s?'':'<button class="btn btn-sm" data-pattern="'+index+'">Generate Signature</button>'} <span class="c-cm">// 0x${f.off!=null&&f.off!==''?Number(f.off).toString(16):'?'}</span>`);
  }
  if((d.props||[]).length)lines.push('',`${ind}    <span class="c-cm">// properties</span>`);
  for(let p of d.props||[]){
    let acc=(p.g?'get; ':'')+(p.s?'set; ':'');
    lines.push(`${ind}    <span class="c-kw">public${p.static?' static':''}</span> ${code_hl_type(p.type)} <span class="k-property">${esc(p.name)}</span> { <span class="c-kw">${acc}</span>}`);
  }
  if((d.methods||[]).length)lines.push('',`${ind}    <span class="c-cm">// methods</span>`);
  for(let m of d.methods||[]){
    let prms=(m.params||[]).map(p=>`${code_hl_type(p.t)} ${esc(p.n)}`).join(', ');
    let st=m.s?' <span class="c-kw">static</span>':'';
    let addr=m.addr?` <button class="btn btn-sm" data-address="${esc(m.addr)}" onclick="event.stopPropagation();native_snippet(this)">ARM64 · ${esc(m.addr)}</button>`:'';
    lines.push(`${ind}    <span class="c-kw">public</span>${st} ${code_hl_type(m.ret)} <span class="c-mt">${esc(m.name)}</span>(${prms}) {}${addr} ${native_button(m.addr)}`);
  }
  for(const entry of d.events||[])lines.push(`${ind}    <span class="c-kw">event</span> <span class="k-event">${esc(entry.name)}</span>;`);
  if(last)lines.push(ind+'}');
  if(last&&ns)lines.push('}');
  return lines.join('\n');
}

let class_request=null;
async function load_cls(el,asm,ns,name,metadata_only=false,member_index=0){
  if(class_request)class_request.abort();
  const controller=new AbortController();
  class_request=controller;
  document.querySelectorAll('#tree-root .tree-nc').forEach(e=>e.classList.remove('active'));
  if(el)el.classList.add('active');
  cur_asm=asm;cur_ns=ns;cur_cls=name;
  toggle_sidebar(false);
  switch_tab('code');
  const panel=document.getElementById('pnl-code');
  const status=document.createElement('div');
  status.className='empty-pane';
  status.setAttribute('role','status');
  status.textContent='Loading '+(ns?ns+'.':'')+name+'…';
  panel.querySelector('#rewind-class-view')?.rewind_source_dispose?.();panel.replaceChildren(status);
  const current=()=>class_request===controller&&cur_asm===asm&&cur_ns===ns&&cur_cls===name;
  try{
    const params=new URLSearchParams({a:asm,ns,n:name});if(metadata_only)params.set('values','0');
    const response=await fetch('/api/class?'+params,{signal:controller.signal});
    const d=await response.json();
    if(!current())return;
    if(response.ok===false||d?.error||!d?.name||['fields','props','methods','events'].some(key=>d[key]!=null&&!Array.isArray(d[key])))
      throw Error(d?.error||'Invalid class metadata');
    if(metadata_only&&(d.asm!==asm||d.ns!==ns||d.name!==name))throw Error('Exact type metadata did not match the selected class');
    let bar=`<div class="mem-bar" style="white-space:normal;position:sticky;top:-8px;margin:-8px -12px 8px;">
      <span class="mem-title grow">${esc((ns?ns+'.':'')+name)}</span><small>${esc(d.asm||asm)}</small>
      <button class="btn btn-sm" onclick="highlight_class(this)" title="Show up to 64 active scene objects of this type">Highlight</button>
      <button class="btn btn-sm" onclick="clear_highlight(this)">Clear highlight</button>
      <button class="btn btn-sm" data-rewind-source onclick="rewind_show_class_inline(this)">Recovered C# · local</button>
      <button class="btn btn-sm" onclick="fieldSignature()">Generate Signature</button>
      <button class="btn btn-sm" onclick="switch_tab('inst')">${ic('database')} Instances</button>
      <button class="btn btn-sm btn-blu" onclick="open_static_controller()">${ic('gamepad-2')} Inspect static</button>
      <button class="btn btn-sm" onclick="calls_watch_class('${esc(ns)}','${esc(name)}')">${ic('eye')} Watch all</button>
    </div>`;
    const groups=['fields','props','methods','events'];
    const total=groups.reduce((sum,key)=>sum+(d[key]?.length||0),0), page_size=300;
    panel.innerHTML=bar+(d.values===false?'<div role="status" class="ws-hint">Metadata only: static values unavailable.</div>':'')
      +'<div hidden id="field-signature"></div><pre id="class_source"></pre>';
    const code=panel.querySelector('#class_source');
    const render=(start=0)=>{
      const end=Math.min(total,Math.max(start+page_size,member_index+1)),slice={...d};
      let offset=0;
      for(const key of groups){
        const members=d[key]||[];
        slice[key]=end<=offset||start>=offset+members.length?[]:members.slice(Math.max(0,start-offset),end-offset);
        offset+=members.length;
      }
      const block=document.createElement('div');
      block.innerHTML=format_code(slice,!start,end===total);
      code.append(block);
      if(arguments.length>5&&member_index>=start&&member_index<end){
        const hit=block.querySelectorAll('.k-field,.k-property,.c-mt,.k-event')[member_index-start];
        if(hit){hit.style.background='var(--sel)';hit.scrollIntoView({block:'nearest'});}
      }
      for(const button of block.querySelectorAll('[data-pattern]'))button.onclick=()=>fieldSignature(slice.fields[Number(button.dataset.pattern)]);
      if(end<total)load_near_end(code,()=>render(end));
    };
    render();
    const recovered=panel.querySelector('[data-rewind-source]');
    if(recovered&&current()&&arguments.length<6)await rewind_show_class_inline(recovered,true);
    if(current())return d;
  }catch(error){
    if(!current())return;
    status.textContent='Could not load class: '+error.message+' ';
    const retry=document.createElement('button');
    retry.className='btn';
    retry.textContent='Retry';
    retry.onclick=()=>load_cls(el,asm,ns,name);
    status.append(retry);
  }finally{if(class_request===controller)class_request=null;}
}

const insp={d:null,asm:'',ns:'',cls:'',addr:'0x0',scope:'all',kinds:{property:true,field:true,method:true},filter:'',auto:false,timer:null,watched:{}};

function insp_short(t){return String(t||'').replace(/^System\./,'');}

let inspector_request=null,inspector_edit_revision=0;
document.getElementById('ctrl-insp').addEventListener('input',event=>{
  if(event.target.closest('#insp-list'))++inspector_edit_revision;
});
async function insp_load_watched(signal){
  const watched=Object.create(null);
  const data=await fetch('/api/calls/methods',{signal,cache:'no-store'}).then(response=>response.json()).catch(()=>null);
  for(const method of Array.isArray(data?.methods)?data.methods:[])if(typeof method?.a==='string')watched[method.a.toUpperCase()]=method.id;
  return watched;
}

async function load_controller(keep){
  if(inspector_request){
    if(keep)return;
    inspector_request.abort();
  }
  const controller=new AbortController();
  inspector_request=controller;
  const signal=controller.signal;
  if(!keep)document.querySelector('#pnl-ctrl .scene-mgr').classList.add('viewing');
  const controls=['addr','asm','ns','cls'].map(key=>document.getElementById('ctrl-'+key));
  const selection=controls.map(el=>el.value);
  const [addr,asm,ns,cls]=selection;
  const edit_revision=inspector_edit_revision;
  const box=document.getElementById('ctrl-insp');
  const is_current=()=>inspector_request===controller&&controls.every((el,i)=>el.value===selection[i]);
  const active_member=()=>document.activeElement?.matches('#insp-list input:not([readonly]),#insp-list select,#insp-list textarea');
  const show_refresh_status=message=>{
    const status=document.getElementById('insp-refresh-status');
    if(status&&status.textContent!==message)status.textContent=message;
  };
  const show_changed=()=>{
    if(!keep&&inspector_request===controller)box.textContent='Target changed. Select Inspect Target to load it.';
  };
  if(!keep)box.innerHTML='<div class="ws-hint" style="text-align:center;padding:30px;">Loading target...</div>';
  try{
    const params=new URLSearchParams({addr,asm,ns,cls});
    const response=await fetch('/api/controller/inspect?'+params,{signal,cache:'no-store'});
    const data=await response.json();
    if(response.ok===false||data?.error||!data?.name||['fields','methods'].some(key=>data[key]!=null&&!Array.isArray(data[key])))
      throw Error(data?.error||'Target class or instance not found');
    if(!is_current()){show_changed();return;}
    if(!keep){
      const watched=await insp_load_watched(signal);
      if(!is_current()){show_changed();return;}
      insp.watched=watched;
      insp.scope='all';
    }else if(inspector_edit_revision!==edit_revision||active_member()){
      show_refresh_status('Refresh deferred while editing.');
      return;
    }
    Object.assign(insp,{d:data,addr,asm,ns,cls});
    if(keep&&document.getElementById('insp-list')){
      insp_list();
      show_refresh_status('');
    }else insp_render();
  }catch(error){
    if(!is_current()){show_changed();return;}
    if(keep)show_refresh_status('Refresh failed; showing previous values. '+error.message);
    else box.textContent=error.message;
  }finally{if(inspector_request===controller)inspector_request=null;}
}

function insp_render(){
  let d=insp.d,box=document.getElementById('ctrl-insp');
  let full=(d.ns?d.ns+'.':'')+d.name;
  let inst=/^0x0*$/.test(insp.addr)||document.getElementById('ctrl-static').checked?'static (no instance)':'instance '+esc(insp.addr);
  let seg=(id,l)=>`<button class="${insp.scope===id?'on':''}" onclick="insp_scope('${id}')">${l}</button>`;
  let chip=(k,l)=>`<span class="chip k-${k}${insp.kinds[k]?' on':''}" onclick="insp_kind('${k}')">${inspector_icon(k)}${l}</span>`;
  box.innerHTML=`<div class="mem-head"><div class="mem-title">${esc(full)}</div><div class="mem-sub">Assembly: ${esc(d.asm||insp.asm)} &middot; ${inst}</div></div>
  <div class="mem-bar"><span class="mem-name"><span class="lab">Filter</span></span>
    <input class="inp grow" id="insp-filter" placeholder="Filter names..." value="${esc(insp.filter)}" oninput="insp.filter=this.value;insp_list()">
    <button class="btn btn-sm" onclick="load_controller(true)">${ic('refresh-cw')} Update values</button>
    <label class="chip${insp.auto?' on':''}" onclick="insp_auto(this)"><span class="sq"></span>Auto-update</label></div>
  <div class="mem-bar"><span class="lab" style="color:var(--fg-mut)">Scope</span><div class="seg">${seg('all','All')}${seg('instance','Instance')}${seg('static','Static')}</div>
    <div class="chips">${chip('property','Property')}${chip('field','Field')}${chip('method','Method')}</div></div>
  <div id="insp-refresh-status" role="status" class="ws-hint"></div>
  <div id="insp-list"></div>`;
  insp_list();
}

function insp_scope(s){insp.scope=s;insp_render();}
function insp_kind(k){insp.kinds[k]=!insp.kinds[k];insp_render();}
function insp_auto(el){
  insp.auto=!insp.auto;el.classList.toggle('on',insp.auto);
  clearInterval(insp.timer);insp.timer=null;
  if(insp.auto)insp.timer=setInterval(()=>{if(document.hidden)return;
    if(!document.getElementById('pnl-ctrl').classList.contains('active')){return;}
    let a=document.activeElement;
    if(a&&a.closest&&a.closest('#insp-list'))return;
    load_controller(true);
  },1500);
}

function value_inner(r,da,dis){
  let html=build_field_row(r,da,dis,true,true);
  let s=html.indexOf('<div class="val">')+17;
  return html.slice(s,html.length-12);
}

function insp_list(){
  let d=insp.d;if(!d)return;
  let q=(insp.filter||'').trim().toLowerCase(),rows=[];
  let ok_scope=s=>insp.scope==='all'||(insp.scope==='static'?s:!s);
  for(let f of d.fields||[]){
    let kind=f.isProp?'property':'field';
    if(!insp.kinds[kind]||!ok_scope(!!f.static))continue;
    if(q&&!(f.name||'').toLowerCase().includes(q))continue;
    rows.push({kind,f});
  }
  rows.sort((a,b)=>(a.kind===b.kind?0:(a.kind==='property'?-1:1)));
  if(insp.kinds.method){
    (d.methods||[]).forEach((m,idx)=>{
      if(!ok_scope(!!m.s))return;
      if(q&&!(m.name||'').toLowerCase().includes(q))return;
      rows.push({kind:'method',m,idx});
    });
  }
  let total=rows.length;
  rows=rows.slice(0,700);
  let h='';
  for(let r of rows){
    if(r.kind==='method')h+=method_row(r.m,r.idx);
    else h+=field_row(r.f,r.kind);
  }
  if(total>rows.length)h+=`<div class="ws-hint">Showing ${rows.length} of ${total}, refine the filter</div>`;
  document.getElementById('insp-list').innerHTML=h||'<div class="ws-hint" style="padding:20px;text-align:center;">Nothing matches</div>';
}

function field_row(f,kind){
  let da=`data-addr="${esc(insp.addr)}" data-tt="instance" data-pid="${esc(f.name)}" data-vt="${esc(f.type)}" data-ip="${f.isProp?'true':'false'}" data-static="${f.static?'true':'false'}"`;
  let dis=f.canWrite===false?'disabled':'';
  return `<div class="mrow"><div class="mn k-${kind}">${inspector_icon(kind)}<span class="d">${esc(f.decl||insp.cls)}.</span>${esc(f.name)}${f.static?'<span class="sc">static</span>':''}</div><div class="mv"><div class="mline"><span class="ty">${esc(insp_short(f.type))}</span>${value_inner(f,da,dis)}</div></div></div>`;
}

function method_row(m,idx){
  let prim=['System.Int32','Int32','int','System.Single','Single','float','System.Double','Double','double','System.Boolean','Boolean','bool','System.String','String','string','System.Int64','Int64','long','System.UInt32','UInt32','uint','System.Byte','Byte','byte','System.Int16','Int16','short','UnityEngine.Vector3','Vector3','UnityEngine.Color','Color','UnityEngine.Vector2','Vector2'];
  let params='';
  (m.params||[]).forEach((p,pidx)=>{
    let is_obj=!prim.includes(p.t);
    let input_id=`marg-input-${idx}-${pidx}`;
    params+=`<div class="mline"><span class="ty">${esc(insp_short(p.t))}</span><input type="text" id="${input_id}" class="inp marg-${idx}" data-type="${esc(p.t)}" placeholder="${is_obj?'0x... '+esc(p.n):esc(p.n)}">`;
    if(is_obj)params+=`<button class="btn btn-sm btn-blu" onclick="open_instance_picker('${esc(p.t)}','${input_id}')" title="Pick live instance">${ic('mouse-pointer-click')}</button>`;
    params+='</div>';
  });
  let watched=m.addr&&insp.watched[String(m.addr).toUpperCase()]!==undefined;
  let n=(m.params||[]).length;
  return `<div class="mrow"><div class="mn k-method">${inspector_icon("method")}<span class="d">${esc(m.decl||insp.cls)}.</span>${esc(m.name)}${m.s?'<span class="sc">static</span>':''}</div><div class="mv">${params}<div class="mline"><button class="btn btn-sm" onclick="exec_method('${esc(insp.asm)}','${esc(insp.ns)}','${esc(insp.cls)}','${esc(m.name)}',${m.s?'true':'false'},'${esc(insp.addr)}',${idx})">Evaluate (${n})</button><button class="btn btn-sm${watched?' btn-grn':''}" title="Watch calls and callers" onclick="watch_member('${esc(m.addr||'')}',this)">${ic(watched?'eye-off':'eye')}</button>${native_button(m.addr)}<span class="ev" id="mres-${idx}">Not yet evaluated (${esc(insp_short(m.ret))})</span></div></div></div>`;
}

async function watch_member(addr,btn){
  if(!addr)return;
  let key=addr.toUpperCase();
  if(insp.watched[key]!==undefined){
    await fetch('/api/calls/unwatch_method',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({m:insp.watched[key]})});
    delete insp.watched[key];
    btn.classList.remove('btn-grn');btn.innerHTML=ic('eye');return;
  }
  let d=await fetch('/api/calls/watch_method',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({asm:insp.asm,ns:insp.ns,cls:insp.cls,addr})}).then(r=>r.json()).catch(()=>({error:'request failed'}));
  if(d.ok){insp.watched[key]=d.m;btn.classList.add('btn-grn');btn.innerHTML=ic('eye-off');}
  else notice('Watch failed: '+(d.error||'unknown'));
}

async function exec_method(asm,ns,cls,m_name,is_static,addr,idx){
  let args=Array.from(document.querySelectorAll(`.marg-${idx}`)).map(el=>({t:el.getAttribute('data-type'),v:el.value}));
  let res=document.getElementById(`mres-${idx}`);
  res.className='ev';res.textContent='Invoking...';
  let d=await fetch('/api/invoke',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({asm,ns,cls,method:m_name,static:is_static,instance:addr,args})}).then(r=>r.json()).catch(()=>({ok:false,error:'request failed'}));
  let rm=d.ok?String(d.value).match(/ @ 0x([0-9A-Fa-f]+)/):null;
  let open_btn=rm&&!/^0+$/.test(rm[1])?` <button class="btn btn-sm" onclick="open_object_ref('${rm[1]}')">${ic('external-link')}</button>`:'';
  res.className='ev ok';
  res.innerHTML=d.ok?`${esc(d.value)}${open_btn}`:`<span style="color:var(--mth)">${esc(d.error)}</span>`;
}

let signal_active=false,signal_view_epoch=0;
let signal_frame_loop_running=false,signal_abort=null;
let signal_frame_id=0;
let signal_mode='locked';
let signal_input_socket=null;
let signal_pending_mouse_move=null;
let signal_mouse_frame=0;
let signal_pressed_keys=new Map();
let signal_pressed_buttons=new Set();
let signal_frames_count=0;
let signal_fps_started=0;
let signal_last_status=0;
let signal_decoder=null;
let signal_decoder_key='';
let signal_context=null;
function signal_draw_frame(frame,width,height){
  const canvas=document.getElementById('signal-canvas');
  if(!canvas||!signal_active)return;
  if(canvas.width!==width||canvas.height!==height){canvas.width=width;canvas.height=height;}
  if(!signal_context||signal_context.canvas!==canvas)signal_context=canvas.getContext('2d',{alpha:false,desynchronized:true});
  if(signal_context)signal_context.drawImage(frame,0,0,width,height);
}
let signal_decoder_config=null;
let signal_decoder_needs_keyframe=true;
let signal_status_timer=null,signal_capture_request=null,signal_capture_sample=null;

function signal_send_input(event){
  if(!signal_active)return;
  const socket=signal_input_socket;
  if(socket&&socket.readyState===WebSocket.OPEN){
    try{socket.send(JSON.stringify({events:[event]}));return;}catch(e){}
  }
  fetch('/api/signal/input',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({events:[event]}),keepalive:true}).catch(()=>{});
}

function signal_flush_mousemove(){
  if(signal_mouse_frame){cancelAnimationFrame(signal_mouse_frame);signal_mouse_frame=0;}
  if(!signal_pending_mouse_move)return;
  const event=signal_pending_mouse_move;
  signal_pending_mouse_move=null;
  signal_send_input(event);
}

function signal_queue_event(event){
  if(!signal_active)return;
  if(event.type==='mouse_move'){
    if(signal_pending_mouse_move){
      signal_pending_mouse_move.dx+=event.dx||0;
      signal_pending_mouse_move.dy+=event.dy||0;
      signal_pending_mouse_move.x=event.x;
      signal_pending_mouse_move.y=event.y;
    }else{
      signal_pending_mouse_move={...event};
    }
    if(!signal_mouse_frame)signal_mouse_frame=requestAnimationFrame(signal_flush_mousemove);
    return;
  }
  signal_flush_mousemove();
  signal_send_input(event);
}

function signal_update_status(text){
  const el=document.getElementById('signal-status');
  if(el)el.textContent=text;
}

function signal_show_capture_stats(data,now=performance.now()){
  const info=document.getElementById('signal-capture-stats');
  if(!info)return;
  if(!data?.enabled||!data.encoder_ready){
    info.hidden=true;
    signal_capture_sample=null;
    return;
  }
  const key=[data.source_mode,data.codec,data.width,data.height,data.fps_target].join(':');
  const current={key,now,frames:Number(data.captured_frames),drops:Number(data.dropped_input_frames)};
  const previous=signal_capture_sample;
  signal_capture_sample=current;
  const source={unity_camera_render_texture:'Camera texture',rgba_byte_buffer:'Pixel buffer',screen_framebuffer_legacy:'Framebuffer'}[data.source_mode]||'Camera capture';
  const labels=[source,data.width+'×'+data.height,data.fps_target+' requested fps'];
  if(Number.isFinite(data.effective_capture_fps))labels.push(data.effective_capture_fps+' capture limit');
  if(Number.isFinite(data.game_update_fps)){
    const baseline=Number.isFinite(data.baseline_game_fps)?' (baseline '+data.baseline_game_fps.toFixed(1)+')':'';
    labels.push(data.game_update_fps.toFixed(1)+' Unity update fps'+baseline);
  }
  const protection={sampling:'Sampling before camera render',game_slow:'Protecting game FPS',capture_cost:'Capture CPU budget',capture_spikes:'Capture spikes',readback_busy:'GPU readback busy',yielding_to_game:'Capture paused for the game'};
  if(Object.prototype.hasOwnProperty.call(protection,data.game_protection_state))labels.push(protection[data.game_protection_state]);
  if(previous?.key===key&&now>previous.now&&current.frames>=previous.frames){
    labels.push(((current.frames-previous.frames)*1000/(now-previous.now)).toFixed(1)+' capture fps');
    if(current.drops>previous.drops)labels.push((current.drops-previous.drops)+' input drops');
  }
  const text=labels.join(' · ');
  if(info.textContent!==text)info.textContent=text;
  info.hidden=false;
}

async function signal_status_refresh(){
  if(!signal_active||document.hidden||signal_capture_request)return;
  const epoch=signal_view_epoch,controller=new AbortController();
  signal_capture_request=controller;
  const timeout=setTimeout(()=>controller.abort(),5000);
  const is_current=()=>signal_active&&epoch===signal_view_epoch&&signal_capture_request===controller;
  try{
    const response=await fetch('/api/signal/capture/status',{cache:'no-store',signal:controller.signal});
    if(!is_current())return;
    if(!response.ok){signal_show_capture_stats(null);signal_update_status('Capture status unavailable · HTTP '+response.status);return;}
    const data=await response.json();
    if(!is_current())return;
    if(data.error){signal_show_capture_stats(null);signal_update_status(data.error);return;}
    signal_show_capture_stats(data);
    if(!data.enabled){signal_update_status('Waiting for a camera stream');return;}
    const codec=data.codec?String(data.codec).toUpperCase()+' ':'';
    if(!data.encoder_ready){signal_update_status('Starting Android MediaCodec '+codec+'encoder');return;}
    if(!signal_last_h264_time&&!data.captured_frames)signal_update_status('Camera selected · waiting for the first frame');
  }catch(error){if(is_current()){signal_show_capture_stats(null);signal_update_status('Capture status unavailable');}}
  finally{
    clearTimeout(timeout);
    if(signal_capture_request===controller)signal_capture_request=null;
  }
}

async function signal_configure_decoder(codec,width,height){
  if(!('VideoDecoder' in window)||!('EncodedVideoChunk' in window))throw new Error('This browser does not support WebCodecs decoding');
  const key=[codec,width,height].join(':');
  if(signal_decoder?.state==='configured'&&signal_decoder_key===key)return;
  const session=signal_view_epoch;
  if(signal_decoder){try{signal_decoder.close();}catch(e){}}
  const config={codec,codedWidth:width,codedHeight:height,hardwareAcceleration:'prefer-hardware',optimizeForLatency:true,latencyMode:'realtime'};
  let support=await VideoDecoder.isConfigSupported(config);
  if(!support.supported){
    delete config.hardwareAcceleration;
    delete config.latencyMode;
    support=await VideoDecoder.isConfigSupported(config);
  }
  if(!support.supported)throw new Error('The browser decoder does not support '+codec);
  if(!signal_active||session!==signal_view_epoch)return;
  signal_decoder=new VideoDecoder({
    output(frame){
      try{
        if(!signal_active||session!==signal_view_epoch)return;
        signal_last_h264_time=performance.now();
        signal_draw_frame(frame,frame.displayWidth||frame.codedWidth,frame.displayHeight||frame.codedHeight);
        signal_frames_count++;
        const empty=document.getElementById('signal-empty');
        if(empty)empty.style.display='none';
        const now=performance.now();
        if(!signal_fps_started)signal_fps_started=now;
        if(now-signal_last_status>1000){
          const fps=signal_frames_count*1000/Math.max(1,now-signal_fps_started);
          signal_update_status(codec+' · '+fps.toFixed(1)+' browser fps · '+frame.displayWidth+'×'+frame.displayHeight);
          signal_frames_count=0;
          signal_fps_started=now;
          signal_last_status=now;
        }
      }catch(error){}
      finally{frame.close();}
    },
    error(error){if(session===signal_view_epoch){signal_update_status('Video decoder: '+error.message);signal_decoder_needs_keyframe=true;}}
  });
  signal_decoder_config=support.config||config;
  signal_decoder.configure(signal_decoder_config);
  signal_decoder_key=key;
  signal_decoder_needs_keyframe=true;
}

function signal_read_u64(view,offset){
  if(view.getBigUint64)return Number(view.getBigUint64(offset,true));
  return view.getUint32(offset,true)+view.getUint32(offset+4,true)*4294967296;
}

async function signal_decode_packet(codec,width,height,pts,keyframe,discontinuity,data){
  if(signal_decoder?.state!=='configured'||signal_decoder_key!==[codec,width,height].join(':'))await signal_configure_decoder(codec,width,height);
  if(!signal_active||signal_decoder?.state!=='configured')return;
  if(discontinuity){
    signal_decoder.reset();
    signal_decoder.configure(signal_decoder_config);
    signal_decoder_needs_keyframe=true;
  }
  if(signal_decoder.decodeQueueSize>4){
    signal_decoder.reset();signal_decoder.configure(signal_decoder_config);signal_decoder_needs_keyframe=true;
  }
  if(keyframe)signal_decoder_needs_keyframe=false;
  if(!signal_decoder_needs_keyframe&&signal_decoder.state==='configured'){
    signal_decoder.decode(new EncodedVideoChunk({type:keyframe?'key':'delta',timestamp:pts,data}));
  }
}

async function signal_video_loop(){
  if(signal_frame_loop_running)return;
  signal_frame_loop_running=true;
  while(signal_active&&!document.hidden){
    let reader=null;
    try{
      signal_abort=new AbortController();
      const response=await fetch('/api/signal/stream',{cache:'no-store',signal:signal_abort.signal});
      if(!response.ok||!response.body)throw new Error('Signal stream connection failed: HTTP '+response.status);
      reader=response.body.getReader();
      let storage=new Uint8Array(65536),used=0;
      signal_update_status('Connected · receiving video stream');
      while(signal_active&&!document.hidden){
        const result=await reader.read();
        if(result.done)break;
        if(!result.value||!result.value.length)continue;
        const size=used+result.value.length;
        if(size>32*1024*1024)throw Error('Oversized video chunk');
        if(size>storage.length){
          const next=new Uint8Array(Math.max(size,storage.length*2));
          next.set(storage.subarray(0,used));storage=next;
        }
        storage.set(result.value,used);
        let buffer=storage.subarray(0,size);
        while(buffer.length>=40){
          if(buffer[0]!==83||buffer[1]!==71||buffer[2]!==78||buffer[3]!==49||buffer[4]!==1)throw new Error('Invalid Signal stream packet');
          const view=new DataView(buffer.buffer,buffer.byteOffset,buffer.byteLength);
          const keyframe=buffer[5]===1;
          const discontinuity=buffer[6]===1;
          const codecLength=buffer[7];
          const packetId=signal_read_u64(view,8);
          const pts=signal_read_u64(view,16);
          const width=view.getUint32(28,true);
          const height=view.getUint32(32,true);
          const dataLength=view.getUint32(36,true);
          const packetLength=40+codecLength+dataLength;
          if(codecLength===0||codecLength>128||dataLength>16*1024*1024)throw new Error('Invalid Signal frame dimensions');
          if(buffer.length<packetLength)break;
          const codec=new TextDecoder().decode(buffer.subarray(40,40+codecLength));
          const payload=buffer.subarray(40+codecLength,packetLength);
          buffer=buffer.subarray(packetLength);
          signal_frame_id=packetId;
          await signal_decode_packet(codec,width,height,pts,keyframe,discontinuity,payload);
        }
        used=buffer.length;
        if(used && buffer.byteOffset)storage.copyWithin(0,buffer.byteOffset,buffer.byteOffset+used);
      }
    }catch(e){
      if(signal_active)signal_update_status(e.message||'Signal stream error');
    }finally{
      if(reader){try{await reader.cancel();reader.releaseLock();}catch(e){}}
    }
    if(signal_active)await new Promise(resolve=>setTimeout(resolve,500));
  }
  signal_frame_loop_running=false;
}

let signal_jpeg_loop_running=false;
let signal_last_h264_time=0;

function signal_ws_url(){
  return 'ws://'+location.hostname+':'+(Number(location.port||80)+1)+'/api/signal/ws';
}

async function signal_ws_loop(){
  let ever_open=false;
  let frames=0;
  let started=performance.now();
  while(signal_active){
    const outcome=await new Promise(resolve=>{
      let socket=null;
      try{socket=new WebSocket(signal_ws_url());}catch(e){resolve('fail');return;}
      socket.binaryType='blob';
      let pending=null;
      let drawing=false;
      let opened=false;
      const watchdog=setInterval(()=>{
        if(!signal_active||(!opened&&performance.now()-created>2500)){try{socket.close();}catch(e){}}
      },300);
      const created=performance.now();
      const pump=async()=>{
        if(drawing)return;
        drawing=true;
        while(pending){
          const blob=pending;
          pending=null;
          try{
            const bitmap=await createImageBitmap(blob);
            const canvas=document.getElementById('signal-canvas');
            if(canvas){
              if(canvas.width!==bitmap.width||canvas.height!==bitmap.height){canvas.width=bitmap.width;canvas.height=bitmap.height;}
              canvas.getContext('2d',{alpha:false,desynchronized:true}).drawImage(bitmap,0,0);
            }
            const empty=document.getElementById('signal-empty');
            if(empty)empty.style.display='none';
            frames++;
            const now=performance.now();
            if(now-started>1000){
              signal_update_status('JPEG WebSocket · '+(frames*1000/(now-started)).toFixed(1)+' fps · '+bitmap.width+'×'+bitmap.height);
              frames=0;
              started=now;
            }
            bitmap.close();
          }catch(e){}
        }
        drawing=false;
      };
      socket.onopen=()=>{opened=true;ever_open=true;signal_input_socket=socket;signal_update_status('Connected · JPEG and input over WebSocket');};
      socket.onmessage=(event)=>{
        if(performance.now()-signal_last_h264_time<=2000)return;
        pending=event.data;
        pump();
      };
      socket.onerror=()=>{};
      socket.onclose=()=>{clearInterval(watchdog);if(signal_input_socket===socket)signal_input_socket=null;if(opened&&signal_active)signal_release_keys();resolve(opened?'closed':'fail');};
    });
    if(outcome==='fail'&&!ever_open)return false;
    if(signal_active)await new Promise(resolve=>setTimeout(resolve,500));
  }
  return true;
}

async function signal_jpeg_loop(){
  if(signal_jpeg_loop_running)return;
  signal_jpeg_loop_running=true;
  if(await signal_ws_loop()){signal_jpeg_loop_running=false;return;}
  let last_id=0;
  let frames=0;
  let started=performance.now();
  while(signal_active){
    try{
      const response=await fetch('/api/signal/frame?after='+last_id,{cache:'no-store'});
      if(response.status===200){
        const id=Number(response.headers.get('X-Signal-Frame-Id')||0);
        const blob=await response.blob();
        if(id>0)last_id=id;
        if(performance.now()-signal_last_h264_time>2000){
          const bitmap=await createImageBitmap(blob);
          const canvas=document.getElementById('signal-canvas');
          if(canvas){
            if(canvas.width!==bitmap.width||canvas.height!==bitmap.height){canvas.width=bitmap.width;canvas.height=bitmap.height;}
            canvas.getContext('2d',{alpha:false,desynchronized:true}).drawImage(bitmap,0,0);
          }
          const empty=document.getElementById('signal-empty');
          if(empty)empty.style.display='none';
          frames++;
          const now=performance.now();
          if(now-started>1000){
            signal_update_status('JPEG · '+(frames*1000/(now-started)).toFixed(1)+' fps · '+bitmap.width+'×'+bitmap.height);
            frames=0;
            started=now;
          }
          bitmap.close();
        }
      }else if(response.status!==204){
        await new Promise(resolve=>setTimeout(resolve,500));
      }
    }catch(e){
      await new Promise(resolve=>setTimeout(resolve,500));
    }
  }
  signal_jpeg_loop_running=false;
}

async function signal_copy_lua_example(){
  const code="local config = {\n    width = 640,\n    height = 360,\n    fps = 30,\n    bitrate = 4000000,\n    camera_name = nil,\n    tick_class = \"OVRManager\",\n    tick_method = \"LateUpdate\",\n    tick_assembly = nil,\n    move_speed = 3,\n    fast_multiplier = 4,\n    look_sensitivity = 0.12\n}\n\nlocal options = ...\nif type(options) ~= \"table\" then options = {} end\nlocal following = options.source ~= nil\nlocal stop_encoder = options.stop or signal.stop_camera\nif not following then\n    if signal_stream_stop then pcall(signal_stream_stop) end\n    pcall(stop_encoder)\nelse\n    config.width, config.height = options.width, options.height\n    config.fps, config.bitrate = options.fps, options.bitrate\nend\n\nlocal camera_class = find_class(\"UnityEngine.Camera\")\nlocal legacy_timing = options.protect_game == nil\nlocal time_class = not legacy_timing and find_class(\"UnityEngine.Time\") or nil\nlocal protect_game = options.protect_game == true\nlocal lightweight_camera = options.lightweight_camera == true\nlocal publish_texture_frame = signal.publish_render_texture_frame\nlocal capture_rates = {config.fps}\nfor _, rate in ipairs({45, 30, 24, 20, 15, 10, 5}) do\n    if rate < config.fps then capture_rates[#capture_rates + 1] = rate end\nend\nlocal capture_level = 1\nlocal highest_capture_level = 1\nif protect_game then\n    while capture_rates[capture_level] > 30 do capture_level = capture_level + 1 end\nend\nlocal render_texture_class = find_class(\"UnityEngine.RenderTexture\")\nlocal texture_class = find_class(\"UnityEngine.Texture2D\")\nlocal game_object_class = find_class(\"UnityEngine.GameObject\")\nlocal rect_class = find_class(\"UnityEngine.Rect\")\n\nlocal state = {\n    source = nil,\n    capture_object = nil,\n    capture_camera = nil,\n    render_texture = nil,\n    readback_texture = nil,\n    rect_value = nil,\n    task_id = nil,\n    frame_index = 0,\n    submitted_frames = 0,\n    running = false,\n    capture_backend = nil,\n    yaw = 0,\n    pitch = 0,\n    pos_x = 0,\n    pos_y = 0,\n    pos_z = 0,\n    keys = {},\n    last_move = get_time(),\n    last_report = get_time(),\n    last_diagnose = 0,\n    reset_latch = false\n}\n\nlocal metrics = {\n    running = false, rendered_frames = 0, skipped_pending = 0, missed_intervals = 0,\n    render_ms_total = 0, render_ms_max = 0, submit_ms_total = 0, submit_ms_max = 0,\n    protect_game = protect_game, lightweight_camera = lightweight_camera,\n    effective_capture_fps = capture_rates[capture_level],\n    capture_ceiling_fps = capture_rates[highest_capture_level],\n    game_protection_state = legacy_timing and \"legacy_interval\" or (protect_game and \"sampling\" or \"fixed\"),\n    protection_changes = 0, rest_count = 0\n}\noptions.capture_metrics = metrics\n\nlocal bindings = {\n    forward = {\"KeyW\", \"W\", \"w\"},\n    back = {\"KeyS\", \"S\", \"s\"},\n    left = {\"KeyA\", \"A\", \"a\"},\n    right = {\"KeyD\", \"D\", \"d\"},\n    up = {\"Space\", \" \", \"KeyE\", \"E\", \"e\"},\n    down = {\"ControlLeft\", \"ControlRight\", \"Control\", \"KeyQ\", \"Q\", \"q\"},\n    fast = {\"ShiftLeft\", \"ShiftRight\", \"Shift\"},\n    reset = {\"KeyR\", \"R\", \"r\"}\n}\n\nlocal function safe_get(object, name)\n    local ok, value = pcall(function() return object[name] end)\n    if ok then return value end\n    return nil\nend\n\nlocal function safe_set(object, name, value)\n    if value == nil then return end\n    pcall(function() object[name] = value end)\nend\n\nlocal function report_game_budget()\n    if type(signal.report_game_capture_timing) == \"function\" then\n        signal.report_game_capture_timing(metrics.game_update_fps, metrics.baseline_game_fps,\n            metrics.effective_capture_fps, metrics.game_protection_state)\n    end\nend\n\nlocal function new_game_window(now, frame)\n    state.game_window = {started = now, frame = frame, work = 0, renders = 0, pending = 0, slow_frames = 0}\nend\n\nlocal function set_capture_level(level, now, reason)\n    capture_level = level\n    metrics.effective_capture_fps = capture_rates[level]\n    metrics.game_protection_state = reason\n    metrics.protection_changes = metrics.protection_changes + 1\n    state.next_capture = now + 1 / metrics.effective_capture_fps\n    state.healthy_windows = 0\nend\n\nlocal function game_budget_ready(now, unity_frame)\n    if not protect_game then return true end\n    local window = state.game_window\n    local valid_counter = type(unity_frame) == \"number\" and unity_frame >= 0\n    if not window then\n        new_game_window(now, unity_frame)\n        return false\n    end\n    local elapsed = now - window.started\n    if elapsed < 0 or elapsed > 2.5 or (valid_counter and type(window.frame) == \"number\" and unity_frame < window.frame) then\n        new_game_window(now, unity_frame)\n        state.next_capture = nil\n        state.healthy_windows = 0\n        return metrics.game_protection_state ~= \"sampling\"\n    end\n    if elapsed >= 0.7 then\n        local fps\n        if valid_counter and type(window.frame) == \"number\" and unity_frame > window.frame then\n            local sample = (unity_frame - window.frame) / elapsed\n            if sample >= 5 and sample <= 300 then fps = sample end\n        end\n        metrics.game_update_fps = fps\n        if metrics.game_protection_state == \"sampling\" then\n            metrics.baseline_game_fps = fps\n            metrics.game_protection_state = fps and \"protected\" or \"cpu_budget_only\"\n        elseif not state.rest_until or now >= state.rest_until then\n            local baseline = metrics.baseline_game_fps\n            local below_baseline = baseline and fps and fps < baseline * 0.88\n            local near_baseline = baseline and fps and fps >= baseline * 0.95\n            local busy = window.work / elapsed > 0.20\n            local spiky = window.slow_frames >= 2\n            local backpressure = window.pending >= 2 and window.pending > window.renders\n            if below_baseline or busy or spiky or backpressure then\n                state.healthy_windows = 0\n                local reason = below_baseline and \"game_slow\"\n                    or (busy and \"capture_cost\" or (spiky and \"capture_spikes\" or \"readback_busy\"))\n                if capture_level < #capture_rates then\n                    set_capture_level(capture_level + 1, now, reason)\n                elseif below_baseline and fps < baseline * 0.75 and window.renders > 0 then\n                    state.rest_until = now + 0.9\n                    metrics.game_protection_state = \"yielding_to_game\"\n                    metrics.rest_count = metrics.rest_count + 1\n                    state.next_capture = state.rest_until\n                end\n            elseif near_baseline and not backpressure and window.renders >= 2 and capture_level > highest_capture_level\n                and window.work / window.renders * capture_rates[capture_level - 1] < 0.14 then\n                state.healthy_windows = (state.healthy_windows or 0) + 1\n                if state.healthy_windows >= 4 then\n                    set_capture_level(capture_level - 1, now, \"recovering\")\n                end\n            else\n                state.healthy_windows = 0\n            end\n        end\n        new_game_window(now, unity_frame)\n        report_game_budget()\n    end\n    if state.rest_until then\n        if now < state.rest_until then return false end\n        state.rest_until = nil\n        metrics.game_protection_state = \"protected\"\n        state.next_capture = nil\n        report_game_budget()\n    end\n    return metrics.game_protection_state ~= \"sampling\"\nend\n\nlocal function held(name)\n    for _, id in ipairs(bindings[name]) do\n        if state.keys[id] then return true end\n    end\n    return false\nend\n\nlocal function list_cameras()\n    local result = {}\n    local ok, found = pcall(find_objects_of_type, \"UnityEngine.Camera\")\n    if not ok or not found then return result end\n    local items = found\n    if type(found) ~= \"table\" then\n        local converted_ok, converted = pcall(to_table, found)\n        items = converted_ok and converted or {}\n    end\n    for _, camera in ipairs(items) do\n        if is_valid(camera) then\n            local name = safe_get(camera, \"name\")\n            if name ~= \"signal_capture_camera\" then\n                table.insert(result, camera)\n            end\n        end\n    end\n    return result\nend\n\nlocal function pick_camera()\n    local cameras = list_cameras()\n    for index, camera in ipairs(cameras) do\n        print(index, safe_get(camera, \"name\"), \"enabled\", tostring(safe_get(camera, \"enabled\")), \"depth\", tostring(safe_get(camera, \"depth\")))\n    end\n    if config.camera_name then\n        for _, camera in ipairs(cameras) do\n            if safe_get(camera, \"name\") == config.camera_name then return camera end\n        end\n    end\n    local main_camera = safe_get(camera_class, \"main\")\n    if main_camera and is_valid(main_camera) then return main_camera end\n    for _, camera in ipairs(cameras) do\n        if safe_get(camera, \"enabled\") then return camera end\n    end\n    return cameras[1]\nend\n\nlocal function read_rect_size(rect)\n    local rect_width = safe_get(rect, \"m_Width\")\n    local rect_height = safe_get(rect, \"m_Height\")\n    if rect_width == nil then rect_width = safe_get(rect, \"width\") end\n    if rect_height == nil then rect_height = safe_get(rect, \"height\") end\n    return rect_width, rect_height\nend\n\nlocal function make_rect(camera, width, height)\n    local ok, rect = pcall(function() return camera.pixelRect end)\n    if not ok or not rect then\n        local created_ok, created = pcall(function() return rect_class:new(0, 0, width, height) end)\n        if created_ok and created then return created end\n        error(\"could not build UnityEngine.Rect\")\n    end\n    local rect_width, rect_height = read_rect_size(rect)\n    if rect_width ~= width or rect_height ~= height then\n        safe_set(rect, \"m_XMin\", 0)\n        safe_set(rect, \"m_YMin\", 0)\n        safe_set(rect, \"m_Width\", width)\n        safe_set(rect, \"m_Height\", height)\n        safe_set(rect, \"x\", 0)\n        safe_set(rect, \"y\", 0)\n        safe_set(rect, \"width\", width)\n        safe_set(rect, \"height\", height)\n    end\n    return rect\nend\n\nlocal function sync_camera()\n    local source = state.source\n    local target = state.capture_camera\n    if not is_valid(source) or not is_valid(target) then return false end\n    safe_set(target, \"fieldOfView\", safe_get(source, \"fieldOfView\"))\n    safe_set(target, \"nearClipPlane\", safe_get(source, \"nearClipPlane\"))\n    safe_set(target, \"farClipPlane\", safe_get(source, \"farClipPlane\"))\n    safe_set(target, \"orthographicSize\", safe_get(source, \"orthographicSize\"))\n    safe_set(target, \"cullingMask\", safe_get(source, \"cullingMask\"))\n    safe_set(target, \"clearFlags\", safe_get(source, \"clearFlags\"))\n    safe_set(target, \"backgroundColor\", safe_get(source, \"backgroundColor\"))\n    if lightweight_camera then\n        safe_set(target, \"allowHDR\", false)\n        safe_set(target, \"allowMSAA\", false)\n        safe_set(target, \"depthTextureMode\", 0)\n    else\n        safe_set(target, \"depthTextureMode\", safe_get(source, \"depthTextureMode\"))\n    end\n    safe_set(target, \"stereoTargetEye\", 0)\n    return true\nend\n\nlocal function reset_to_source()\n    local source = state.source\n    if not is_valid(source) then return end\n    local position = source.transform.position\n    state.pos_x = position.x\n    state.pos_y = position.y\n    state.pos_z = position.z\n    local euler = safe_get(source.transform, \"eulerAngles\")\n    local pitch = euler and euler.x or 0\n    local yaw = euler and euler.y or 0\n    if pitch > 180 then pitch = pitch - 360 end\n    state.pitch = math.max(-89, math.min(89, pitch))\n    state.yaw = yaw\nend\n\nlocal function update_fly()\n    local clock = get_time()\n    local dt = math.min(0.25, math.max(0, clock - state.last_move))\n    state.last_move = clock\n    if held(\"reset\") then\n        if not state.reset_latch then\n            state.reset_latch = true\n            reset_to_source()\n        end\n    else\n        state.reset_latch = false\n    end\n    if state.prev_pitch == state.pitch and state.prev_yaw == state.yaw and not state.reset_latch\n        and not held(\"forward\") and not held(\"back\") and not held(\"left\") and not held(\"right\")\n        and not held(\"up\") and not held(\"down\") then return end\n    local yaw_rad = math.rad(state.yaw)\n    local pitch_rad = math.rad(state.pitch)\n    local sin_yaw = math.sin(yaw_rad)\n    local cos_yaw = math.cos(yaw_rad)\n    local sin_pitch = math.sin(pitch_rad)\n    local cos_pitch = math.cos(pitch_rad)\n    local forward_x = cos_pitch * sin_yaw\n    local forward_y = -sin_pitch\n    local forward_z = cos_pitch * cos_yaw\n    local right_x = cos_yaw\n    local right_z = -sin_yaw\n    local axis_forward = (held(\"forward\") and 1 or 0) - (held(\"back\") and 1 or 0)\n    local axis_right = (held(\"right\") and 1 or 0) - (held(\"left\") and 1 or 0)\n    local axis_up = (held(\"up\") and 1 or 0) - (held(\"down\") and 1 or 0)\n    local move_x = forward_x * axis_forward + right_x * axis_right\n    local move_y = forward_y * axis_forward + axis_up\n    local move_z = forward_z * axis_forward + right_z * axis_right\n    local length = math.sqrt(move_x * move_x + move_y * move_y + move_z * move_z)\n    if length > 0 then\n        local speed = config.move_speed * (held(\"fast\") and config.fast_multiplier or 1)\n        local scale = speed * dt / length\n        state.pos_x = state.pos_x + move_x * scale\n        state.pos_y = state.pos_y + move_y * scale\n        state.pos_z = state.pos_z + move_z * scale\n    end\n    if length == 0 and state.prev_pitch == state.pitch and state.prev_yaw == state.yaw and not state.reset_latch then return end\n    state.prev_pitch, state.prev_yaw = state.pitch, state.yaw\n    local transform = state.transform\n    transform.position = vec3(state.pos_x, state.pos_y, state.pos_z)\n    transform.eulerAngles = vec3(state.pitch, state.yaw, 0)\nend\n\nlocal function register_input()\n    signal.keyboard(function(key, key_state, event)\n        local down = key_state == \"down\"\n        local code = event and event.code\n        if key and key ~= \"\" then state.keys[key] = down or nil end\n        if code and code ~= \"\" then state.keys[code] = down or nil end\n    end)\n    signal.mouse_move(function(dx, dy)\n        state.yaw = state.yaw + dx * config.look_sensitivity\n        state.pitch = math.max(-89, math.min(89, state.pitch + dy * config.look_sensitivity))\n    end)\nend\n\nlocal function unregister_input()\n    pcall(signal.keyboard, nil)\n    pcall(signal.mouse_move, nil)\n    state.keys = {}\nend\n\nlocal function destroy_all()\n    state.running = false\n    metrics.running = false\n    if not following then unregister_input() end\n    if state.task_id then cancel(state.task_id) end\n    state.task_id = nil\n    pcall(stop_encoder)\n    if state.capture_camera and is_valid(state.capture_camera) then\n        pcall(function() state.capture_camera.enabled = false end)\n        pcall(function() state.capture_camera.targetTexture = nil end)\n    end\n    if state.render_texture and is_valid(state.render_texture) and not (signal.retire_texture and signal.retire_texture(state.render_texture)) then\n        pcall(function() state.render_texture:Release() end)\n        pcall(function() state.render_texture:destroy() end)\n    end\n    if state.readback_texture and is_valid(state.readback_texture) then\n        pcall(function() state.readback_texture:destroy() end)\n    end\n    if state.capture_object and is_valid(state.capture_object) then\n        pcall(function() state.capture_object:destroy() end)\n    end\n    state.capture_object = nil\n    state.capture_camera = nil\n    state.render_texture = nil\n    state.readback_texture = nil\n    state.rect_value = nil\n    state.capture_backend = nil\nend\n\nlocal function create_capture()\n    local capture_object = game_object_class:new(\"signal_capture_camera\")\n    if not is_valid(capture_object) then error(\"could not create capture GameObject\") end\n    state.capture_object = capture_object\n    capture_object:SetActive(false)\n    local capture_camera = capture_object:add_component(\"UnityEngine.Camera\")\n    if not is_valid(capture_camera) then error(\"could not add Camera component\") end\n    state.capture_camera = capture_camera\n    state.render = capture_camera:get_method(\"Render\", 0)\n    assert(state.render and state.render:is_valid(), \"Camera.Render unavailable\")\n    state.transform = capture_camera.transform\n    state.source_transform = state.source.transform\n    reset_to_source()\n    local render_texture = render_texture_class:new(config.width, config.height, 24)\n    if not is_valid(render_texture) then error(\"could not create RenderTexture\") end\n    state.render_texture = render_texture\n    local created_ok, created = pcall(function() return render_texture:Create() end)\n    if not created_ok or created == false then error(\"could not create native RenderTexture storage\") end\n    sync_camera()\n    capture_camera.targetTexture = render_texture\n    state.rect_value = make_rect(capture_camera, config.width, config.height)\n    capture_camera.enabled = false\n    capture_object:SetActive(true)\n    capture_camera.enabled = false\n    if not following then signal.set_codec(\"h265\") end\n    local fresh_texture = not legacy_timing and type(publish_texture_frame) == \"function\"\n    state.capture_backend = signal.start_render_texture_encoder(render_texture, config.width, config.height, config.fps, config.bitrate, fresh_texture)\n    if state.capture_backend == \"buffer\" then\n        if protect_game then\n            while capture_rates[highest_capture_level] > 30 do highest_capture_level = highest_capture_level + 1 end\n            metrics.capture_ceiling_fps = capture_rates[highest_capture_level]\n        end\n        local readback_texture = texture_class:new(config.width, config.height, 4, false)\n        if not is_valid(readback_texture) then error(\"could not create ReadPixels Texture2D\") end\n        state.readback_texture = readback_texture\n    elseif state.capture_backend ~= \"texture\" and state.capture_backend ~= \"async_buffer\" then\n        error(\"unknown native encoder input mode: \" .. tostring(state.capture_backend))\n    end\n    metrics.capture_backend = state.capture_backend\n    print(\"encoder input\", state.capture_backend, \"resolution\", config.width, config.height, \"fps\", config.fps, \"bitrate\", config.bitrate)\nend\n\nlocal function capture_buffer_frame()\n    local previous = safe_get(render_texture_class, \"active\")\n    local read_ok, read_error = pcall(function()\n        render_texture_class.active = state.render_texture\n        state.readback_texture:ReadPixels(state.rect_value, 0, 0, false)\n    end)\n    local restore_ok, restore_error = pcall(function() render_texture_class.active = previous end)\n    if not read_ok then error(\"ReadPixels failed: \" .. tostring(read_error)) end\n    if not restore_ok then error(\"could not restore RenderTexture.active: \" .. tostring(restore_error)) end\n    if signal.push_texture and signal.push_texture(state.readback_texture, config.width, config.height) then\n        state.submitted_frames = state.submitted_frames + 1\n        return\n    end\n    local raw = state.readback_texture:GetPixels32()\n    if not raw then error(\"could not read RGBA pixels from Texture2D\") end\n    if not signal.push_rgba(raw, config.width, config.height) then error(\"native encoder rejected the RGBA frame\") end\n    state.submitted_frames = state.submitted_frames + 1\nend\n\nlocal function capture_legacy_frame()\n    if not state.running then return end\n    if signal.encoder_running and not signal.encoder_running() then destroy_all() return end\n    if signal.encoder_ready and not signal.encoder_ready() then return end\n    if not is_valid(state.source) or not is_valid(state.capture_camera) or not is_valid(state.render_texture) then\n        destroy_all()\n        return\n    end\n    if state.capture_backend == \"async_buffer\" and signal.readback_pending and signal.readback_pending() then\n        metrics.skipped_pending = metrics.skipped_pending + 1\n        return\n    end\n    local now = get_time()\n    if now >= (state.next_sync or 0) then\n        sync_camera()\n        state.next_sync = now + 0.5\n    end\n    if following then\n        local src, dst = state.source_transform, state.transform\n        dst.position = options.position or src.position\n        if options.rotation then dst.eulerAngles = options.rotation else dst.rotation = src.rotation end\n    else\n        update_fly()\n    end\n    state.render()\n    state.frame_index = state.frame_index + 1\n    metrics.rendered_frames = state.frame_index\n    if state.capture_backend == \"buffer\" then\n        capture_buffer_frame()\n    elseif state.capture_backend == \"async_buffer\" then\n        signal.request_render_texture_readback(state.render_texture)\n    end\nend\n\nlocal function capture_frame()\n    if not state.running then return end\n    if signal.encoder_running and not signal.encoder_running() then destroy_all() return end\n    local now = get_time()\n    if signal.encoder_ready and not signal.encoder_ready() then return end\n    local unity_frame = safe_get(time_class, \"frameCount\")\n    if type(unity_frame) == \"number\" and unity_frame == state.last_unity_frame then return end\n    state.last_unity_frame = unity_frame\n    if not game_budget_ready(now, unity_frame) then return end\n    local capture_interval = 1 / metrics.effective_capture_fps\n    local capture_slack = math.min(0.002, capture_interval * 0.1)\n    local due = state.next_capture or now\n    if now + capture_slack < due then return end\n    local intervals = math.floor((now + capture_slack - due) / capture_interval) + 1\n    state.next_capture = due + intervals * capture_interval\n    metrics.missed_intervals = metrics.missed_intervals + intervals - 1\n    if not is_valid(state.source) or not is_valid(state.capture_camera) or not is_valid(state.render_texture) then\n        print(\"camera or RenderTexture became invalid, stopping\")\n        destroy_all()\n        return\n    end\n    if state.capture_backend == \"async_buffer\" and signal.readback_pending and signal.readback_pending() then\n        metrics.skipped_pending = metrics.skipped_pending + 1\n        if state.game_window then state.game_window.pending = state.game_window.pending + 1 end\n        return\n    end\n    if now >= (state.next_sync or 0) then\n        sync_camera()\n        state.next_sync = now + 0.5\n    end\n    if following then\n        local src, dst = state.source_transform, state.transform\n        dst.position = options.position or src.position\n        if options.rotation then dst.eulerAngles = options.rotation else dst.rotation = src.rotation end\n    else\n        update_fly()\n    end\n    local render_started = get_time()\n    state.render()\n    local render_done = get_time()\n    local render_ms = (render_done - render_started) * 1000\n    metrics.render_ms_total = metrics.render_ms_total + render_ms\n    metrics.render_ms_max = math.max(metrics.render_ms_max, render_ms)\n    metrics.rendered_frames = metrics.rendered_frames + 1\n    state.frame_index = state.frame_index + 1\n    if state.capture_backend == \"buffer\" then\n        capture_buffer_frame()\n    elseif state.capture_backend == \"async_buffer\" then\n        signal.request_render_texture_readback(state.render_texture)\n    elseif type(publish_texture_frame) == \"function\" then\n        if not publish_texture_frame() then error(\"Signal texture encoder is no longer active\") end\n    end\n    local submit_done = get_time()\n    if state.game_window then\n        local elapsed = math.max(0, submit_done - now)\n        state.game_window.work = state.game_window.work + elapsed\n        state.game_window.renders = state.game_window.renders + 1\n        local budget = math.max(0.010, 0.65 / (metrics.baseline_game_fps or 60))\n        if elapsed > budget then state.game_window.slow_frames = state.game_window.slow_frames + 1 end\n    end\n    local submit_ms = (submit_done - render_done) * 1000\n    metrics.submit_ms_total = metrics.submit_ms_total + submit_ms\n    metrics.submit_ms_max = math.max(metrics.submit_ms_max, submit_ms)\nend\n\nlocal function tick()\n    if not state.running then return end\n    local ok, err = pcall(legacy_timing and capture_legacy_frame or capture_frame)\n    if not ok then\n        print(\"capture error\", err)\n        destroy_all()\n    end\nend\n\nif not following then\n    signal_stream_stop = destroy_all\nend\n\nif config.tick_class and config.tick_method and not has_tick_hook() then\n    if config.tick_assembly then\n        print(\"tick hook\", pcall(set_tick_hook, config.tick_class, config.tick_method, config.tick_assembly))\n    else\n        print(\"tick hook\", pcall(set_tick_hook, config.tick_class, config.tick_method))\n    end\nend\npcall(dev.main_tasks, true)\n\nstate.source = options.source or pick_camera()\nassert(state.source and is_valid(state.source), \"No Unity Camera found\")\nprint(\"source camera\", safe_get(state.source, \"name\"))\n\nlocal ok, err = pcall(create_capture)\nif not ok then\n    destroy_all()\n    error(err)\nend\n\nif not following then register_input() end\nstate.last_move = get_time()\nstate.running = true\nmetrics.running = true\nif not legacy_timing then report_game_budget() end\nlocal queued = false\nlocal function run_frame()\n    queued = false\n    tick()\nend\nlocal interval = legacy_timing and 1 / math.max(1, config.fps) or 0\nlocal scheduled, task_or_error = pcall(every, interval, function()\n    if queued or not state.running then return end\n    if is_main_thread() then tick() return end\n    queued = true\n    local ok, err = pcall(main_thread, run_frame)\n    if not ok then\n        queued = false\n        state.running, metrics.running = false, false\n        cancel(state.task_id)\n        print(\"Signal dispatch failed; stop the camera on the Unity main thread\", err)\n    end\nend)\nif not scheduled then\n    destroy_all()\n    error(task_or_error)\nend\nstate.task_id = task_or_error\nprint(\"Signal started\", config.width, config.height, config.fps, state.capture_backend)\nreturn destroy_all\n";
  try{await navigator.clipboard.writeText(code);signal_update_status('Lua camera example copied');}
  catch(e){const area=document.createElement('textarea');area.value=code;area.readOnly=true;area.style.cssText='position:fixed;inset:10%;width:80%;height:80%;z-index:99999';document.body.append(area);area.onblur=()=>area.remove();area.focus();area.select();}
}

function signal_request_fullscreen(){
  const stage=document.getElementById('signal-stage');
  if(stage&&stage.requestFullscreen)stage.requestFullscreen({navigationUI:'hide'}).catch(()=>{});
}

function signal_lock_state(){
  const stage=document.getElementById('signal-stage');
  const locked=document.pointerLockElement===stage;
  stage.classList.toggle('signal-locked',locked);
  const button=document.getElementById('signal-lock');
  button.textContent=locked?'Release mouse':'Lock mouse';
  if(!locked)signal_release_keys();
  if(signal_active&&signal_mode==='locked')signal_update_status(locked?'Mouse captured · Esc releases':'Click the video to capture the mouse');
}

async function signal_request_pointer_lock(){
  const stage=document.getElementById('signal-stage');
  if(!signal_active||document.pointerLockElement===stage)return;
  if(!stage.requestPointerLock){signal_update_status('Pointer lock unavailable in this browser');return;}
  stage.focus({preventScroll:true});
  try{await stage.requestPointerLock();}
  catch(error){signal_lock_state();signal_update_status('Capture denied. Click the video to retry.');}
}

function signal_toggle_lock(){
  if(!signal_active)signal_enter();
  if(document.pointerLockElement){document.exitPointerLock();return;}
  document.getElementById('signal-mode').value='locked';
  signal_set_mode('locked');
}

function signal_set_mode(mode){
  signal_mode=mode==='free'?'free':'locked';
  const stage=document.getElementById('signal-stage');
  if(stage){
    signal_lock_state();
    if(signal_mode==='locked'&&signal_active)signal_request_pointer_lock();
    if(signal_mode==='free'&&document.pointerLockElement)document.exitPointerLock();
  }
}

function signal_pointer_position(event){
  const stage=document.getElementById('signal-stage');
  const rect=stage.getBoundingClientRect();
  if(document.pointerLockElement===stage)return{x:0.5,y:0.5};
  return{x:Math.max(0,Math.min(1,(event.clientX-rect.left)/rect.width)),y:Math.max(0,Math.min(1,(event.clientY-rect.top)/rect.height))};
}

function signal_keydown(event){
  if(!signal_active)return;
  if(event.code==='Escape'){
    if(document.pointerLockElement)document.exitPointerLock();
    return;
  }
  if(event.code==='Tab'||event.metaKey)return;
  if(event.target&&event.target.closest&&event.target.closest('button,input,textarea,select,.signal-hud,[contenteditable="true"]'))return;
  if(signal_mode==='locked'&&document.pointerLockElement!==signal_stage)return;
  if(signal_mode==='free'&&(!event.target?.nodeType||!signal_stage.contains(event.target)))return;
  event.preventDefault();
  event.stopPropagation();
  if(!signal_pressed_keys.has(event.code)){
    const key=event.code==='Space'?'Space':event.key&&event.key.length===1?event.key.toUpperCase():event.key;
    signal_pressed_keys.set(event.code,key||event.code);
    signal_queue_event({type:'key_down',key:key||event.code,code:event.code});
  }
}

function signal_keyup(event){
  if(!signal_active)return;
  const tracked=signal_pressed_keys.has(event.code);
  if(!tracked)return;
  event.preventDefault();
  event.stopPropagation();
  if(tracked){
    const key=signal_pressed_keys.get(event.code);
    signal_pressed_keys.delete(event.code);
    signal_queue_event({type:'key_up',key,code:event.code});
  }
}

function signal_mousemove(event){
  if(signal_mode==='locked'&&document.pointerLockElement!==signal_stage)return;
  if(!signal_active||(event.target&&event.target.closest&&event.target.closest('.signal-hud')))return;
  const pos=signal_pointer_position(event);
  signal_queue_event({type:'mouse_move',x:pos.x,y:pos.y,dx:event.movementX||0,dy:event.movementY||0});
}

function signal_mousedown(event){
  if(signal_mode==='locked'&&document.pointerLockElement!==signal_stage)return;
  if(!signal_active||(event.target&&event.target.closest&&event.target.closest('.signal-hud')))return;
  event.preventDefault();
  if(signal_pressed_buttons.has(event.button))return;
  signal_pressed_buttons.add(event.button);
  const pos=signal_pointer_position(event);
  signal_queue_event({type:'mouse_down',button:event.button,x:pos.x,y:pos.y});
}

function signal_mouseup(event){
  if(!signal_active)return;
  const tracked=signal_pressed_buttons.has(event.button);
  if(!tracked)return;
  event.preventDefault();
  if(!tracked)return;
  signal_pressed_buttons.delete(event.button);
  const pos=signal_pointer_position(event);
  signal_queue_event({type:'mouse_up',button:event.button,x:pos.x,y:pos.y});
}

function signal_wheel(event){
  if(signal_mode==='locked'&&document.pointerLockElement!==signal_stage)return;
  if(!signal_active||(event.target&&event.target.closest&&event.target.closest('.signal-hud')))return;
  event.preventDefault();
  signal_queue_event({type:'mouse_wheel',dx:event.deltaX,dy:event.deltaY});
}

function signal_contextmenu(event){
  if(signal_active)event.preventDefault();
}

function signal_release_keys(){
  signal_flush_mousemove();
  for(const [code,key] of signal_pressed_keys)signal_send_input({type:'key_up',key,code});
  for(const button of signal_pressed_buttons)signal_send_input({type:'mouse_up',button});
  signal_pressed_keys.clear();
  signal_pressed_buttons.clear();
}

function signal_enter(){
  if(signal_active)return;
  signal_active=true;
  ++signal_view_epoch;
  signal_frame_id=0;
  signal_frames_count=0;
  signal_fps_started=0;
  signal_last_status=0;
  signal_decoder_needs_keyframe=true;
  const stage=document.getElementById('signal-stage');
  if(stage){
    signal_lock_state();
  }
  signal_video_loop();
  signal_jpeg_loop();
  signal_status_refresh();
  if(signal_status_timer)clearInterval(signal_status_timer);
  signal_status_timer=setInterval(signal_status_refresh,1000);
  signal_update_status('Waiting for signal.start_camera(...) in Lua');
}

function signal_exit(exit_fullscreen,stop=false){
  if(!signal_active&&!exit_fullscreen)return;
  const was_active=signal_active;
  signal_release_keys();
  signal_active=false;
  ++signal_view_epoch;
  if(signal_capture_request){signal_capture_request.abort();signal_capture_request=null;}
  if(signal_abort)signal_abort.abort();
  signal_pending_mouse_move=null;
  if(signal_mouse_frame){cancelAnimationFrame(signal_mouse_frame);signal_mouse_frame=0;}
  if(signal_input_socket){const socket=signal_input_socket;signal_input_socket=null;try{socket.close();}catch(e){}}
  if(signal_status_timer){clearInterval(signal_status_timer);signal_status_timer=null;}
  if(document.pointerLockElement)document.exitPointerLock();
  if(exit_fullscreen&&document.fullscreenElement){
    document.exitFullscreen().catch(()=>{});
  }
  if(signal_decoder){try{signal_decoder.close();}catch(e){}signal_decoder=null;signal_decoder_key='';signal_decoder_config=null;}
  if(was_active)fetch('/api/signal/camera/stop'+(stop?'':'?viewer=1'),{method:'POST',keepalive:true}).catch(()=>{});
  const empty=document.getElementById('signal-empty');
  if(empty)empty.style.display='flex';
  signal_show_capture_stats(null);
  signal_update_status('Signal idle');
}

window.addEventListener('keydown',signal_keydown,true);
window.addEventListener('keyup',signal_keyup,true);
window.addEventListener('blur',signal_release_keys);
document.addEventListener('visibilitychange',()=>{
  if(!signal_active)return;
  if(document.hidden){
    signal_release_keys();
    if(document.pointerLockElement===signal_stage)document.exitPointerLock();
    signal_abort?.abort();
  }else{
    signal_video_loop();
    signal_status_refresh();
  }
});
document.addEventListener('pointerlockchange',signal_lock_state);
document.addEventListener('pointerlockerror',signal_lock_state);
document.addEventListener('fullscreenchange',()=>{
  const stage=document.getElementById('signal-stage');
  if(signal_active&&!document.fullscreenElement)signal_exit(false);
  if(signal_active&&document.fullscreenElement!==stage)signal_update_status('Signal active');
});

async function show_recovery(){
  const blocked=await fetch('/api/recovery').then(r=>r.json()).catch(()=>null);
  if(!blocked)return;
  for(const [feature,note] of Object.entries(blocked)){
    const row=document.createElement('div'),button=document.createElement('button');
    row.dataset.recoveryFeature=feature;
    row.textContent='Previous session ended during '+note+'. Feature paused. ';
    button.className='btn btn-org';
    button.textContent='Re-enable '+feature;
    button.onclick=async()=>{
      const reply=await fetch('/api/recovery?feature='+encodeURIComponent(feature),{method:'POST'});
      if(reply.ok)row.remove();
    };
    row.append(button);
    document.body.prepend(row);
  }
}
show_recovery();

const view_book={"scene":["Scene","Inspect","Browse objects and components","Read the hierarchy, then expand a scene or search loaded branches. Switch to Object Search to look beyond the expanded tree.","Select a GameObject and open its component in Inspector. Filter by field, property or method. Expand gives the component the whole window.","If the tree is empty, load a scene and choose Read hierarchy. Live refreshes loaded branches.","guide/inspection"],"code":["Class","Inspect","Browse assemblies and C# declarations","Open Assemblies. Choose an assembly, namespace and class, or use Search to find a member by name.","Select the address next to a method for an ARM64 preview. Open Instances to find objects of this type.","A declaration can exist without a live instance. Check the assembly and namespace before switching to Instances.","ref/find_class"],"inst":["Instances","Inspect","Find live objects of a class","Choose a class in Assemblies. Filter the list by object name or address. Scroll to load more rows.","Select Open to inspect one instance. Highlight marks its bounds in the scene. Clear highlight removes the marker.","Refresh after changing scenes. An empty list can mean the class has no active objects.","ref/scene_get_objects"],"ctrl":["Members","Inspect","Read fields and inspect a target","Open an object from Instances, or select Pick instance. For a class member select Static and check the assembly, namespace and class.","Choose Inspect target. Check the declared type before editing a field. In the Scene inspector, Evaluate opens one form for all method arguments.","If you changed scenes, pick the object again. Its previous address may no longer be valid.","ref/get_set_field"],"scanner":["Scanner","Inspect","Compare field values across frames","Choose Exact value, enter a known number and select First scan. The result list shows matching fields on active scripts.","Change the value in your scene. Choose Changed or enter its new value and select Refine. This narrows the existing results.","Clear the text filter if you cannot see a match. First scan starts a fresh search. Stop interrupts the current scan.","ref/probe"],"native":["Native","Observe","Read ARM64 instructions and method details","Open a method from Class or choose Methods. Scroll to load more entries. Filter loaded rows only searches the entries already fetched.","Select a row and choose Actions. A right-click opens the same menu. On a wide screen drag the divider to adjust the registers pane.","On a phone use Back to CPU to close the details view. If the index is still loading, wait and retry.","ref/native-preview"],"calls":["Calls","Observe","Review recorded method calls","Start with the call log. Filter by class, method, argument or thread. Turn Follow off to read an earlier event.","Latest per method reduces repeated events. Open Methods to see the current list. Export log saves the visible data.","For a missing entry, expand Filters, limits & diagnostics and choose Skipped methods. Check whether logging is paused.","ref/calls-reasons"],"loops":["Loops","Observe","Review repeating field updates","Check the class, field, target and interval on each active row. Use the filter to isolate one target.","Choose Stop on one row to end that update. Refresh to confirm the row is gone. Stop all affects every listed loop, including filtered rows.","If the list is empty, check Lua > Tasks for scheduled Lua callbacks. Those have a separate lifetime.","ref/cancel"],"ftrack":["Freeze","Observe","Check blocked scene actions","Open Scene and check the Freeze state. This page lists attempts that Freeze intercepted while active.","Filter by caller, action or target. Clear removes the recorded history. It does not resume a game held at startup.","If the game is waiting at launch, use Manager and choose Resume now.","guide/limits"],"lua":["Lua","Develop","Edit files, run scripts and read output","Open Files and choose a workspace file. Use the file toolbar to create a script or upload an asset. On narrow screens the Files button toggles the list.","Run executes the open script. Inspect Output below the editor. Use Tasks for scheduled callbacks and Autorun to review the saved launch script.","Save edits before resetting the Lua state. Export ZIP downloads the workspace. Save on device stores a separate copy on the device.","guide/start"],"signal":["Signal","Develop","View the camera stream and input status","Start one camera example from Lua on the Unity main thread. Return to Signal and check the status above the image.","Use Free mouse for normal pointer movement. On a desktop, Centered mouse and Lock mouse send relative movement. Escape releases the pointer.","If the stream stays blank, confirm that the selected camera is enabled and check camera_status in Lua.","ref/signal_overview"],"mgr":["Manager","Device","Manage startup and automatic scripts","Review the current startup state. Resume now releases a launch hold. Freeze on next launch applies to the next start.","Set a finite timeout in seconds. Zero leaves the hold without a timeout. Check the workspace file path before enabling automatic Lua execution.","Test run now executes the configured file. Read the output before restarting the app.","guide/runtime"],"info":["Game Info","Device","Check Unity, Lua and runtime versions","Read the Unity version, LuaBNM build and IL2CPP variant from the connected app. Refresh after restarting it.","Filter renamed methods by their original or runtime names. The two columns show how a method name changed in this build.","An empty mapping means this build supplied no name map. It does not mean the assembly is empty.","ref/dev_info"],"settings":["Settings","Device","Adjust text, icons and highlights","Change the interface font and size in Appearance. Check the sample before returning to a dense view such as Class.","Set the start and end colors, opacity and width for highlights. Choose Apply to update the visible lines.","Each section has its own Restore defaults button. If browser storage is unavailable, preferences last for this session.","ref/highlight"]};
function show_guide(){
  const key=document.querySelector('.panel.active').id.slice(4);
  const [title,,task,start,use,check]=view_book[key];
  const box=document.getElementById('view_help');
  box.querySelector('h2').textContent=title;
  box.querySelector('section').innerHTML='<strong>'+esc(task)+'</strong><p>'+esc(start)+'</p><p>'+esc(use)+'</p><p class="view_tip">'+esc(check)+'</p>';
  box.querySelector('a').href='https://silenterased.github.io/BNMExplorer/#workspace/'+key;
  box.showModal();
}
function ue_menu(e){
  e?.preventDefault();
  const menu=ue('menu');
  const search=document.getElementById('view_search');
  search.value='';
  menu.showModal();
  search.oninput();
  search.focus();
}
function setup_view_menu(){
  const menu=ue('menu'),search=document.getElementById('view_search'),list=document.getElementById('view_list');
  search.oninput=()=>{
    const query=search.value.toLowerCase().trim();
    list.replaceChildren();
    for(const group of new Set(Object.values(view_book).map(row=>row[1]))){
      const section=document.createElement('section');
      for(const [id,[name,category,summary]] of Object.entries(view_book)){
        if(category!==group||!(name+' '+summary+' '+category).toLowerCase().includes(query))continue;
        if(!section.childElementCount)section.innerHTML='<h3>'+esc(category)+'</h3>';
        const button=document.createElement('button');
        button.type='button';
        button.dataset.panel=id;
        button.setAttribute('aria-current',document.getElementById('pnl-'+id).classList.contains('active')?'page':'false');
        button.innerHTML=ui_icon(id)+'<span>'+esc(name)+'<small>'+esc(summary)+'</small></span>';
        button.onclick=()=>{menu.close();switch_tab(id)};
        section.append(button);
      }
      if(section.childElementCount)list.append(section);
    }
    if(!list.childElementCount)list.textContent='No matching window. Try a shorter name.';
    menu.scrollTop=0;
  };
  search.onkeydown=event=>{
    if(event.key==='Enter'||event.key==='ArrowDown'){
      event.preventDefault();
      const first=list.querySelector('button');
      if(event.key==='Enter')first?.click();else first?.focus();
    }
  };
  list.onkeydown=event=>{
    if(!['ArrowDown','ArrowUp'].includes(event.key))return;
    event.preventDefault();
    const buttons=[...list.querySelectorAll('button')];
    const next=buttons.indexOf(event.target)+(event.key==='ArrowDown'?1:-1);
    (buttons[next]||search).focus();
  };
  menu.addEventListener('click',event=>{if(event.target===menu||event.target.closest('.view_tools button'))menu.close()});
  document.addEventListener('click',event=>{if(event.target.matches('.ue_title span,#ue_windows'))ue_menu(event)});
  document.addEventListener('keydown',event=>{
    if(event.defaultPrevented||event.repeat||document.querySelector('dialog[open],.modal-overlay.open')||document.pointerLockElement)return;
    if((event.ctrlKey||event.metaKey)&&event.key.toLowerCase()==='k')ue_menu(event);
    else if(event.key==='F1'){event.preventDefault();show_guide()}
  });
  for(const title of document.querySelectorAll('.ue_title'))title.oncontextmenu=ue_menu;
}
function ask_value(title,message,value='',options={}){
  const box=document.getElementById('value_box'),input=document.getElementById('value_input');
  if(box.open)return Promise.resolve(null);
  box.querySelector('h2').textContent=title;
  box.querySelector('label').textContent=message;
  input.type=options.min===undefined?'text':'number';
  input.min=options.min??'';
  input.max=options.max??'';
  input.required=options.min!==undefined;
  input.readOnly=!!options.read_only;
  input.value=value;
  box.returnValue='';
  box.querySelector('button[type=submit]').textContent=options.read_only?'Done':'Apply';
  box.showModal();
  input.focus();
  input.select();
  return new Promise(resolve=>box.onclose=()=>resolve(box.returnValue==='apply'?input.value:null));
}
function manual_copy(title,text){
  ask_value(title,'Copy the selected text with your browser or keyboard.',text,{read_only:true});
}
function notice(message){
  const out=document.getElementById('app_notice');
  if(!out)return;
  out.querySelector('span').textContent=String(message);
  out.hidden=false;
  clearTimeout(out.timer);
  out.timer=setTimeout(()=>out.hidden=true,9000);
}
function filter_loops(){
  const query=document.getElementById('loop_filter').value.toLowerCase();
  return loops_items.filter(row=>[row.cls,row.name,row.id].join(' ').toLowerCase().includes(query));
}
function toggle_output(){
  const output=document.getElementById('lua-output'),button=document.getElementById('output_toggle');
  output.hidden=!output.hidden;
  button.setAttribute('aria-expanded',String(!output.hidden));
  button.textContent=output.hidden?'Show output':'Hide output';
}

const compact=matchMedia('(max-width:860px)');
let previous_view='lua';
let inspector_page='code';
const inspector_pages=['code','inst','ctrl'];
for(const id of inspector_pages)document.getElementById('inspect_nav').append(document.getElementById('tab-'+id));
document.getElementById('tab-ctrl').textContent='Members';
const main_tabs=Array.from(document.querySelectorAll('#inspect_nav .tab,.tabs .tab:not(#inspector_home)'));
const export_menu=document.querySelector('.export');
function select_tab(id){
  const current=document.getElementById('tab-'+id);
  if(!main_tabs.includes(current))return false;
  document.getElementById('view_title').textContent=view_book[id][0];
  if(!current.classList.contains('active')){
    previous_view=document.querySelector('.panel.active')?.id.slice(4)||'scene';
    document.getElementById('ue_windows_dock').title='Back to '+view_book[previous_view][0];
    ++navigation_epoch;
  }
  const inspecting=inspector_pages.includes(id);
  if(inspecting)inspector_page=id;
  document.body.classList.toggle('inspecting',inspecting);
  document.getElementById('inspector_home').classList.toggle('active',inspecting);
  document.body.classList.toggle('other',id!=='scene');
  toggle_sidebar(false);
  for(const tab of main_tabs){
    const active=tab===current;
    tab.classList.toggle('active',active);
    tab.tabIndex=active?0:-1;
    tab.setAttribute('aria-selected',String(active));
    document.getElementById(tab.getAttribute('aria-controls')).classList.toggle('active',active);
  }
  const dock=document.querySelector('.main-area>.tabs');
  const active=inspecting?document.getElementById('inspector_home'):current;
  if(active.offsetWidth)dock.scrollLeft=active.offsetLeft-(dock.clientWidth-active.offsetWidth)/2;
  export_menu.open=false;
  if(id==='scene')requestAnimationFrame(paint_scene);
  if(id==='calls')requestAnimationFrame(calls_render);
  return true;
}
function setup_controls(){
  document.querySelector('.tabs').setAttribute('role','tablist');
  for(const tab of main_tabs){
    const panel=document.getElementById(tab.id.replace('tab-','pnl-'));
    tab.setAttribute('role','tab');
    tab.setAttribute('aria-controls',panel.id);
    panel.setAttribute('role','tabpanel');
    panel.setAttribute('aria-labelledby',tab.id);
    tab.addEventListener('keydown',e=>{
      const idx=main_tabs.indexOf(tab);
      const n=main_tabs.length;
      const to={ArrowRight:(idx+1)%n,ArrowLeft:(idx+n-1)%n,Home:0,End:n-1}[e.key];
      if(to===undefined)return;
      e.preventDefault();
      main_tabs[to].focus();
      main_tabs[to].click();
    });
  }
  for(const [id,title] of [['scene','Hierarchy'],['ctrl','Target']]){
    const pane=document.querySelector('#pnl-'+id+' .scene-mgr');
    const back=document.createElement('button');
    back.className='back-pane';
    back.textContent='‹ '+title;
    back.onclick=()=>{
      pane.classList.remove('viewing');
      if(id==='scene')paint_scene();
    };
    pane.insertBefore(back,pane.querySelector('.insp'));
  }
  for(const button of document.querySelectorAll('button[title]')){
    if(!button.textContent.trim())button.setAttribute('aria-label',button.title);
  }
  for(const field of document.querySelectorAll('input[placeholder]'))field.setAttribute('aria-label',field.placeholder);
  for(const el of document.querySelectorAll('.side-tab,.ws-stab,.chip[onclick]')){
    el.tabIndex=0;
    el.setAttribute('role','button');
  }
  for(const modal of document.querySelectorAll('.modal-overlay')){
    modal.setAttribute('role','dialog');
    modal.setAttribute('aria-modal','true');
    const title=modal.querySelector('.modal-hdr span');
    if(title){
      if(!title.id)title.id=modal.id+'-heading';
      modal.setAttribute('aria-labelledby',title.id);
    }
    new MutationObserver(()=>{
      if(modal.classList.contains('open')){
        modal.previous_focus=document.activeElement;
        const first=Array.from(modal.querySelectorAll('input,button')).find(el=>el.offsetWidth&&!el.disabled);
        if(first)first.focus();
      }else if(modal.previous_focus)modal.previous_focus.focus();
    }).observe(modal,{attributes:true,attributeFilter:['class']});
  }
  document.addEventListener('click',e=>{
    if(!export_menu.contains(e.target)||e.target.closest('button'))export_menu.open=false;
  });
  document.addEventListener('keydown',e=>{
    if(e.defaultPrevented||document.querySelector('dialog[open]'))return;
    const modal=Array.from(document.querySelectorAll('.modal-overlay.open')).pop();
    if(modal&&e.key==='Tab'){
      const focus=Array.from(modal.querySelectorAll('input,button,select,textarea,a[href]')).filter(el=>el.offsetWidth&&!el.disabled);
      const first=focus[0],last=focus[focus.length-1];
      if(first&&(e.shiftKey?first:last)===document.activeElement){
        e.preventDefault();
        (e.shiftKey?last:first).focus();
      }
    }
    if(e.key==='Escape'){
      if(modal)modal.click();
      else if(export_menu.open)export_menu.open=false;
      else if(compact.matches){
        toggle_sidebar(false);
        document.getElementById('ws-side').classList.remove('show');
        const back=document.querySelector('.panel.active .viewing .back-pane');
        if(back)back.click();
      }
    }
    if((e.key==='Enter'||e.key===' ')&&e.target.matches('[role=button]')){
      e.preventDefault();
      e.target.click();
    }
  });
  const scene=document.getElementById('scene-tree');
  if(typeof ResizeObserver==='function')new ResizeObserver(()=>{if(scene.clientHeight)requestAnimationFrame(paint_scene);}).observe(scene);
  window.addEventListener('resize',()=>{
    if(compact.matches)document.getElementById('app-sidebar').classList.remove('hidden');
    else toggle_sidebar(false);
    paint_scene();
    if(document.getElementById('pnl-calls').classList.contains('active'))calls_render();
  });
  select_tab('scene');
}

const scanEl=id=>document.getElementById('scan-'+id);
let scanRows=new Map(), scanController=null;
let scan_done=false;

let scan_render_frame=0;
function scan_sync_controls(){
  const mode=scanEl('mode').value;
  const needs_value=mode==='exact'||mode==='bytes';
  scanEl('mode').disabled=!!scanController;
  scanEl('value').disabled=!!scanController||!needs_value;
  scanEl('value').placeholder=mode==='bytes'?'FC E0 ?? 00':'Numeric value';
  scanEl('first').disabled=!!scanController||mode==='changed'||mode==='same';
  scanEl('next').disabled=!!scanController||!scanRows.size;
  scanEl('stop').disabled=!scanController;
}
function scan_schedule_render(){

  if(scan_render_frame)return;
  scan_render_frame=requestAnimationFrame(()=>{
    scan_render_frame=0;
    scanRender();
  });
}
function scanRender(){
  const query=scanEl('filter').value.trim().toLowerCase(), list=scanEl('list');
  const matches=Array.from(scanRows.values()).filter(field=>!query||field.search_text.includes(query));
  const count=matches.length;
  scanEl('count').textContent=count+' filtered · '+scanRows.size+' total';
  append_batches(list,matches,items=>{
  const fragment=document.createDocumentFragment();
  for(const field of items){
    const title=field.decl+'.'+field.name;
    const row=document.createElement('button');
    row.className='scan_row btn';
    const field_name=document.createElement('span'),value=document.createElement('strong');
    field_name.textContent=title;
    value.textContent=String(field.val);
    row.append(field_name,value);
    const meta=document.createElement('span');
    meta.className='scan_meta';

    const bytes=typeof field.hex==='string'?(field.hex.match(/../g)||[]).join(' '):'';
    const offset=Number.isInteger(field.offset)&&field.offset>=0?' + 0x'+field.offset.toString(16):'';
    meta.textContent=field.type+' · 0x'+field.addr+offset+(bytes?' · '+bytes:'')+(field.previous!==undefined?' · was '+field.previous:'');
    row.append(meta);
    row.onclick=()=>open_object_ref(field.addr,field.name);
    fragment.append(row);
  }
  if(!count){
    const empty=document.createElement('div');
    empty.className='empty-pane';
    empty.textContent=query?'No matching fields.':scan_done?'No fields matched this scan.':'Results will appear here. Select a match to inspect its field.';
    fragment.append(empty);
  }
  list.append(fragment);
  });
}
async function scanRun(next){
  if(scanController)return;
  const mode=scanEl('mode').value, status=scanEl('status');
  if(!next&&['changed','same'].includes(mode)){status.textContent='Start with a value, bytes or all numbers.';return;}
  if(next&&!scanRows.size){status.textContent='Run a first scan with matches.';return;}
  scanController=new AbortController();
  const signal=scanController.signal;
  async function get(url,options={}){
    const r=await fetch(url,{...options,signal,cache:'no-store'}), d=await r.json();
    if(!r.ok||d.error)throw Error(d.error||'Scan failed');
    return d;
  }
  scan_sync_controls();
  try{
    const params=new URLSearchParams({mode,q:scanEl('value').value.trim()});
    const prior=new Map();
    if(next&&['changed','same'].includes(mode))for(const f of scanRows.values()){
      if(!prior.has(f.addr))prior.set(f.addr,{});
      prior.get(f.addr)[f.offset]=f.hex;
    }
    status.textContent='Finding active scripts…';
    const data=next?{addresses:[...new Set([...scanRows.values()].map(f=>f.addr))]}:await get('/api/scanner/scripts');
    if(signal.aborted)throw Error('Stopped');
    if(!Array.isArray(data.addresses))throw Error('Invalid scanner response');
    const rows=new Map();
    let i=0,partial=0,missing=0;
    const started=performance.now();
    while(i<data.addresses.length){
      const ids=data.addresses.slice(i,i+128);
      status.textContent='Scripts '+(i+1)+'–'+(i+ids.length)+' / '+data.addresses.length+' · '+rows.size+' matches';
      const batch=await get('/api/scanner/batch?'+params,{
        method:'POST',headers:{'Content-Type':'application/json'},
        body:JSON.stringify(ids.map(addr=>[addr,prior.get(addr)||{}]))
      });
      if(signal.aborted)throw Error('Stopped');
      if(!Array.isArray(batch)||batch.length!==ids.length)throw Error('Incomplete scanner response');
      for(const d of batch){
        const addr=data.addresses[i++];
        if(!d||typeof d.ok!=='boolean'||(d.ok&&!Array.isArray(d.fields)))throw Error('Invalid scanner response');
        if(!d.ok){missing++;continue;}
        if(d.truncated)partial++;
        for(const field of d.fields){
          const key=JSON.stringify([addr,d.asm,d.ns,d.cls,field.decl,field.offset,field.name,field.type]);
          const old=scanRows.get(key);
          if(next&&!old)continue;
          if(rows.size>=50000)throw Error('Over 50,000 matches. Narrow the first scan.');
          const search_text=[field.decl,field.name,field.type,field.val,addr,field.hex].join(" ").toLowerCase();
          rows.set(key,{...field,addr,previous:old?.val,search_text});
        }
      }
    }
    if(signal.aborted)throw Error('Stopped');
    scanRows=rows;
    scan_done=true;

    scanEl("list").scrollTop=0;
    scanRender();
    status.textContent=i+' scripts · '+partial+' partial · '+missing+' unavailable'+(data.total>i?' · '+(data.total-i)+' beyond limit':'')+' · '+((performance.now()-started)/1000).toFixed(2)+' s';
  }catch(e){status.textContent=(signal.aborted?'Stopped':e.message)+' · prior results kept';}
  finally{scanController=null;scan_sync_controls();}
}


let native_history=[],native_index=-1,native_data=null,native_id=0;
function native_button(address){
  return /^(0x)?[0-9a-f]+$/i.test(address||'')?'<button class="btn btn-sm" data-address="'+address+'" onclick="event.stopPropagation();native_open(this.dataset.address)">Open in Native</button>':'';
}
function native_reasons(){
  document.getElementById('calls_reason_query').value=native_data?.name||'';
  calls_reasons(0);
}
async function native_capture(){
  if(!native_data)return;
  const id=native_id,out=document.getElementById('native_capture');
  const data=await fetch('/api/calls/methods',{cache:'no-store'}).then(r=>r.ok?r.json():null).catch(()=>null);
  if(id!==native_id)return;
  const list=Array.isArray(data)?data:data?.methods;
  if(!list){out.textContent='Calls unavailable';return}
  const address=BigInt(native_data.address)-BigInt(native_data.delta);
  const entry=list.find(m=>m.address&&BigInt(m.address)===address);
  out.textContent=entry?(entry.i?'Ignored':'Watching')+' · '+entry.n+' hits · '+entry.recorded+' recorded · '+entry.d+' dropped'+(entry.aliases?.length?' · Ambiguous: '+entry.aliases.join(', '):''):'No matching entry in returned watch list';
}
async function native_post(path,body){
  const data=await fetch(path,{method:'POST',body:new URLSearchParams(body)}).then(r=>r.ok?r.json():null).catch(()=>null);
  if(data?.ok&&native_data)await native_open(native_data.address,native_index);
  if(data?.ok)native_patches();
  document.getElementById('native_status').textContent=data?.ok?'Done':data?.error||'Native unavailable';
}
async function native_patches(){
  const out=native_el('patches');
  const data=await fetch('/api/native/patches',{cache:'no-store'}).then(r=>r.json()).catch(()=>null);
  out.replaceChildren();
  if(!data?.items){out.textContent=data?.error||'Patch list unavailable';return}
  if(!data.items.length)out.textContent='No active patches';
  for(const item of data.items){
    const button=document.createElement('button');
    button.className='btn';
    button.textContent=item.offset+' · '+item.size+' bytes';
    button.onclick=()=>native_open(item.address);
    out.append(button);
  }
}
function native_patch(value){
  native_post('/api/native/patch',{address:document.getElementById('native_patch_at').value,value});
}
function native_restore(address){
  native_post('/api/native/restore',{address});
}
const native_el=id=>document.getElementById('native_'+id);
const native_split=native_el('split');
native_split.onpointerdown=event=>{
  event.preventDefault();
  native_split.setPointerCapture(event.pointerId);
};
native_split.onpointermove=event=>{
  if(!native_split.hasPointerCapture(event.pointerId))return;
  const box=native_el('layout').getBoundingClientRect();
  native_split.value=100*(box.right-event.clientX)/box.width;
  native_split.oninput();
};
function native_select(row){
  if(!row)return;
  if(native_el('patch_at').value!==row.dataset.address)native_el('patch_hex').value='';
  native_el('patch_at').value=row.dataset.address;
  const item=native_data?.rows.find(value=>value.address===row.dataset.address);
  if(item)native_el('status').textContent=native_data.name+' · '+item.address+' · RVA '+item.offset+' · '+item.bytes;
  if(native_el('asm').value)native_preview(false);
  for(const item of row.parentNode.children)item.classList.toggle('native_selected',item===row);
}
function native_active_view(view){
  native_el('views').value=view;
  for(const button of document.getElementsByClassName('native_tabs')[0].querySelectorAll('button')){
    button.setAttribute('aria-pressed',String(button.dataset.view===view));
  }
}
function native_panel(name,view=name){
  const panel=native_el('context');
  panel.hidden=!name;
  native_active_view(view||(native_methods?'methods':'cpu'));
  native_el('split').hidden=!name;
  native_el('heading').textContent={analysis:'Analysis',debug:'CPU state',patch:'Patch tools'}[name]||'';
  for(const key of ['analysis','debug','patch'])native_el(key).hidden=key!==name;
  panel.scrollTop=0;
}
function native_cpu(){
  native_panel('');
  native_abort();
  native_el('hex').checked=false;
  if(native_data)native_render();
  else if(native_history[native_index])native_step(0);
  else native_list(0);
}
function native_menu_open(event){
  const menu=native_el('menu');
  menu.showModal();
  const x=event?.clientX??innerWidth-menu.offsetWidth-12;
  const y=event?.clientY??native_el('actions').getBoundingClientRect().bottom;
  menu.style.left=Math.max(0,Math.min(x,innerWidth-menu.offsetWidth-6))+'px';
  menu.style.top=Math.max(0,Math.min(y,innerHeight-menu.offsetHeight-6))+'px';
}
function native_line_copy(key){
  const row=native_data?.rows.find(item=>item.address===native_el('patch_at').value);
  if(row)native_copy({textContent:row[key]});
  else native_el('status').textContent='Select an instruction first';
}
native_el('rows').addEventListener('click',event=>{
  const row=event.target.closest('tr[data-address]');
  if(!row)return;
  native_select(row);
  if(!event.target.closest('button'))native_el('rows').focus({preventScroll:true});
});
native_el('rows').addEventListener('contextmenu',event=>{
  const row=event.target.closest('tr[data-address]');
  if(!row)return;
  event.preventDefault();
  native_select(row);
  native_menu_open(event);
});
native_el('rows').tabIndex=0;
native_el('rows').addEventListener('keydown',event=>{
  if(!native_data||event.target.closest('button,input'))return;
  const rows=[...native_el('rows').querySelectorAll('tr[data-address]:not([hidden])')];
  const index=rows.findIndex(row=>row.classList.contains('native_selected'));
  if(event.key==='ContextMenu'||event.key==='F10'&&event.shiftKey){event.preventDefault();native_menu_open();return}
  if(event.key==='Enter'&&index>=0){
    const target=native_data.rows.find(item=>item.address===rows[index].dataset.address)?.target;
    if(target)native_open(target);
  }
  if(!['ArrowUp','ArrowDown'].includes(event.key)||!rows.length)return;
  event.preventDefault();
  const row=rows[Math.max(0,Math.min(rows.length-1,index+(event.key==='ArrowDown'?1:-1)))];
  native_select(row);
  row.scrollIntoView({block:'nearest'});
});
function native_step(delta){
  const next=native_index+delta;
  if(native_history[next])native_open(native_history[next],next);
}
let native_job=0;
function native_abort(){
  ++native_job;
  native_el('result').replaceChildren();
}
function native_filter(){
  const q=native_el('find').value.toLowerCase();
  if(native_methods){
    native_methods.matches=q?native_methods.items.filter(item=>item.search.includes(q)):native_methods.items;
    native_el('rows').scrollTop=0;
    native_method_rows();
    return;
  }
  for(const row of native_el('rows').querySelectorAll('tbody tr'))row.hidden=!row.textContent.toLowerCase().includes(q);
  const marker=native_el('rows').querySelector('.more_rows');
  if(marker)marker.hidden=!!q;
}
function native_notes_key(){
  return 'bnm.native.v2.'+native_data.package+'.'+native_data.name+'.'+(BigInt(native_data.offset)-BigInt(native_data.delta)).toString(16);
}
function native_records(){
  try{
    const records=JSON.parse(localStorage.getItem(native_notes_key())||'{}');
    return records&&typeof records==='object'&&!Array.isArray(records)?records:{};
  }catch{return {}}
}
function native_read_notes(rows=native_data.rows){
  const notes={},records=native_records();
  for(const row of rows){
    const record=records[row.offset];
    if(record?.bytes===row.bytes&&typeof record.text==='string')notes[row.offset]=record.text;
  }
  return notes;
}
async function native_note(){
  if(!native_data)return;
  if(!native_data.package){native_el('status').textContent='Game identity unavailable';return}
  const row=native_data.rows.find(r=>r.address===native_el('patch_at').value);
  if(!row)return;
  const records=native_records();
  const selection=native_data;
  const value=await ask_value('Note at '+row.offset,'Clear the text to remove this note.',native_read_notes()[row.offset]||'');
  if(value===null||native_data!==selection)return;
  if(value.trim())records[row.offset]={bytes:row.bytes,text:value.trim().slice(0,512)};
  else delete records[row.offset];
  try{localStorage.setItem(native_notes_key(),JSON.stringify(records))}catch{native_el('status').textContent='Browser storage unavailable';return}
  native_render();
}
function native_notes(){
  if(!native_data)return;
  native_abort();
  const out=native_el('result');
  for(const [offset,record] of Object.entries(native_records())){
    if(!/^0x[0-9a-f]+$/i.test(offset))continue;
    const button=document.createElement('button');
    button.className='btn';
    button.textContent=offset+' · '+record.bytes+' · '+record.text;
    button.onclick=()=>native_open('libil2cpp.so+'+offset);
    out.append(button);
  }
  if(!out.childNodes.length)out.textContent='No notes in this method';
}
async function native_analyze(action){
  if(!native_data){native_el('status').textContent='Open a method first';return}
  native_panel('analysis',['strings','xrefs'].includes(action)?action:'analysis');
  native_abort();
  const job=native_job,data=native_data,out=native_el('result'),items=[],rows=[];
  const request=async(action,offset=0)=>{
    const response=await fetch('/api/native?'+new URLSearchParams({q:data.entry,action,offset}),{cache:'no-store'});
    const result=await response.json();
    if(job!==native_job||data!==native_data)throw Error('Cancelled');
    if(!response.ok||result.error)throw Error(result.error||'Analysis unavailable');
    return result;
  };
  out.textContent='Reading…';
  try{
    if(action==='xrefs'){
      let offset=0;
      do{
        const page=await request(action,offset);
        offset=page.next;
        items.push(...page.items);
        out.textContent='Direct branches and addresses in mapping · '+items.length+' found · '+Math.floor(100*(offset||page.size)/page.size)+'%';
      }while(offset&&items.length<2048);
      if(offset)out.append(' · partial results');
      for(const row of items){
        const button=document.createElement('button');
        button.className='btn';
        button.textContent=row.op+' '+row.name;
        button.onclick=()=>native_open(row.address);
        out.append(document.createElement('br'),button);
      }
      return;
    }
    if(action==='pseudo'){
      const result=await request(action);
      const pre=document.createElement('pre');
      pre.style.whiteSpace='pre-wrap';
      pre.textContent=result.text;
      out.textContent='Estimate · '+result.count+' instructions · '+result.blocks+' blocks · up to 128 instructions';
      out.append(pre);
      return;
    }
    if(data.size>1048576)throw Error('Indexed range exceeds 1 MiB analysis limit');
    if(action==='strings'){
      let offset=0;
      do{
        const page=await request('disasm',offset);
        if(!page.rows.length||page.entry!==data.entry)throw Error('Indexed range changed');
        for(const row of page.rows)if(row.literal&&items.length<1024)items.push(row);
        offset+=page.rows.length*4;
        out.textContent='Reading literals · '+offset+' / '+data.size+' bytes';
        if(!page.next)break;
      }while(offset<data.size&&items.length<1024);
      out.textContent=items.length+' ASCII references'+(offset<data.size||items.length===1024?' · partial':'');
      for(const row of items){
        const button=document.createElement('button');
        button.className='btn';
        button.textContent=row.offset+'  '+JSON.stringify(row.literal);
        button.onclick=()=>native_open(row.address);
        out.append(document.createElement('br'),button);
      }
      return;
    }
    for(let offset=0;offset<data.size;){
      const page=await request('disasm',offset);
      if(!page.rows.length||page.entry!==data.entry)throw Error('Indexed range changed');
      rows.push(...page.rows);
      offset+=page.rows.length*4;
      out.textContent='Exporting '+offset+' / '+data.size;
      if(!page.next)break;
    }
    const link=document.createElement('a');
    link.href=URL.createObjectURL(new Blob([JSON.stringify({name:data.name,entry:data.entry,rows,notes:native_read_notes(rows),package:native_data.package},null,2)],{type:'application/json'}));
    link.download='native-'+data.entry+'.json';
    link.click();
    setTimeout(()=>URL.revokeObjectURL(link.href),30000);
    out.textContent=rows.length+' instructions exported';
  }catch(error){if(job===native_job)out.textContent=error.message}
}
let native_serial=0,native_timer,native_epoch=0;
async function native_request(action,address='',value='',confirm_main='0'){
  return fetch('/api/native/debug',{method:'POST',body:new URLSearchParams({action,address,value,confirm_main})}).then(r=>r.json()).catch(()=>({error:'Debugger unavailable'}));
}
async function native_reload_rows(data,epoch){
  const status=native_el('status');
  const current=()=>epoch===native_epoch&&data===native_data;
  try{
    const query=new URLSearchParams({action:'disasm',q:data.address,offset:0});
    const response=await fetch('/api/native?'+query,{cache:'no-store'});
    if(!response.ok)throw Error('HTTP '+response.status);
    const page=await response.json();
    if(!current())return;
    if(page.error||!page.rows?.length||page.entry!==data.entry||page.address!==data.address)
      throw Error(page.error||'Method changed. Open the method again.');
    if(page.rows.some((row,i)=>row.address!==data.rows[i]?.address))
      throw Error('Instruction range changed. Open the method again.');
    let changed=0;
    for(const [index,row] of page.rows.entries()){
      row.changed=row.bytes!==data.rows[index].bytes;
      if(row.changed)changed++;
      data.rows[index]=row;
    }
    const view=native_el('rows'),top=view.scrollTop,left=view.scrollLeft;
    native_render();
    view.scrollTop=top;
    view.scrollLeft=left;
    status.textContent='Read '+page.rows.length+' instructions at '+data.address+' · '+(changed?changed+' changed':'bytes unchanged');
  }catch(error){
    if(current())status.textContent='Keeping previous instructions · '+error.message;
  }
}
async function native_refresh(reload=false){
  clearTimeout(native_timer);
  const epoch=++native_epoch;
  const state=await native_request('state');
  if(epoch!==native_epoch)return;
  if(state.error){
    native_el('watch').textContent=state.error;
    native_el('info_state').textContent=state.error;
    if(native_el('rows').getClientRects().length)native_timer=setTimeout(native_refresh,2000);
    return;
  }
  const previous=native_el('watch').dataset.pc;
  const active=state.entry!=='0x0';
  native_breaks=active?{[state.entry]:true}:{};
  const paused=state.paused?state.address:'';
  if(paused!==native_paused||native_el('watch').dataset.pc!==state.entry){
    native_paused=paused;
    native_el('watch').dataset.pc=state.entry;
    native_render();
  }
  native_el('watch').textContent=(state.main_refused?'Unity pause skipped. ':'')+(active?(state.paused?'Paused ':state.armed?'Armed ':'Tracing ')+state.entry:'Stopped')+(state.serial?' · hit '+state.serial+' · thread '+state.tid:'');
  native_draw_state(state);
  const format=values=>Object.entries(values||{}).map(([key,value])=>key+'  '+(key==='x17'?'bridge scratch':value)).join('\n');
  native_el('regs').textContent=format(state.registers)||'No register sample yet.';
  native_el('vectors').textContent=format(state.vectors);
  const select=native_el('slot');
  if(select.dataset.mask!==String(state.editable)){
    select.dataset.mask=String(state.editable);
    select.replaceChildren();
    for(let i=0;i<17;i++)if(state.editable&(1<<i))select.add(new Option(i<8?'x'+i:'[sp+'+8*(i-8)+']',i));
  }
  native_serial=state.serial;
  if(native_data&&(reload||(previous&&previous!==state.entry&&(state.entry===native_data.entry||previous===native_data.entry)))){
    await native_reload_rows(native_data,epoch);
    if(epoch!==native_epoch)return;
  }
  if(active&&native_el('rows').getClientRects().length)native_timer=setTimeout(native_refresh,state.paused||state.armed?180:650);
}
async function native_command(action){
  if(action==='set'&&(!native_el('slot').value||!native_el('value').value.trim())){native_el('status').textContent='Select an editable integer argument and enter a value';return}
  const address=['resume','set'].includes(action)?String(native_serial):native_data?.entry;
  const value=action==='set'?native_el('slot').value+'='+native_el('value').value.trim():native_el('condition').value.replace(/\s+/g,'');
  if(!address&&action!=='stop')return;
  const main=action==='pause'&&native_el('allow_main').checked;
  if(main&&!confirm('Pausing Unity can freeze rendering and the headset. Android may close the app. Continue?'))return;
  native_el('allow_main').checked=false;
  const data=native_data;
  const result=await native_request(action,address,value,main?'1':'0');
  if(data!==native_data)return;
  native_el('status').textContent=result.error||'Done';
  await native_refresh(!result.error&&['hook','pause','stop'].includes(action));
}
let native_previous_regs={};
function native_draw_state(state){
  const grid=native_el('regs_grid'),regs=state.registers||{};
  const names=Object.keys(regs);
  grid.replaceChildren();
  if(!names.length){grid.textContent='No register sample yet. Set a breakpoint, then trigger the method.';}
  const order=[...Array(31).keys()].map(i=>'x'+i).concat(['sp','nzcv','fpcr','fpsr']);
  for(const name of order.filter(n=>n in regs)){
    const value=regs[name]==='0x0'||/^0x0+$/.test(regs[name])?'0x0':regs[name];
    const label=document.createElement('span');
    label.className='reg_name';label.textContent=name==='x29'?'fp':name==='x30'?'lr':name;
    const cell=document.createElement('span');
    cell.className='reg_value'+(value==='0x0'?' zero':'')+(native_previous_regs[name]!==undefined&&native_previous_regs[name]!==value?' changed':'');
    cell.textContent=name==='x17'?'(bridge scratch)':value;
    cell.title='Click to copy';
    cell.onclick=()=>native_copy({textContent:value});
    grid.append(label,cell);
  }
  native_previous_regs=Object.fromEntries(names.map(n=>[n,regs[n]]));
  const flags=native_el('flags');
  flags.replaceChildren();
  if(regs.nzcv!==undefined){
    const word=Number(BigInt(regs.nzcv)&0xffffffffn);
    for(const [letter,bit] of [['N',31],['Z',30],['C',29],['V',28]]){
      const item=document.createElement('span');
      item.textContent=letter+' '+((word>>>bit)&1);
      if((word>>>bit)&1)item.className='on';
      flags.append(item);
    }
  }
  const frames=native_el('frames_list');
  frames.replaceChildren();
  (state.frames||[]).forEach((frame,index)=>{
    const [address,...rest]=frame.split(' ');
    const row=document.createElement('button');
    row.title='Open in CPU';
    const depth=document.createElement('span');depth.className='depth';depth.textContent='#'+index;
    row.append(depth,document.createTextNode(address+' '+rest.join(' ')));
    row.onclick=()=>native_open(address);
    frames.append(row);
  });
  native_el('frames').textContent=(state.frames||[]).join('\n');
  const active=state.entry&&state.entry!=='0x0';
  const info=native_el('info_state');
  info.className=state.paused?'paused':active?'armed':'';
  info.textContent=(state.main_refused?'Unity pause skipped · ':'')+(active?(state.paused?'PAUSED':state.armed?'ARMED':'TRACING')+' '+state.entry+(state.serial?' · sample #'+state.serial+' · thread '+state.tid:' · waiting for a call'):'No breakpoint');
  native_el('run').disabled=!state.paused;
}
function native_title(){
  native_el('info_name').textContent=native_data?native_data.name+'+'+native_data.delta+' · '+native_data.size+' bytes':'No method open';
}
document.addEventListener('keydown',event=>{
  if(!document.getElementById('pnl-native')?.classList.contains('active')||event.target.closest('input,textarea,select'))return;
  const key=event.key;
  if(event.ctrlKey&&key.toLowerCase()==='g'){event.preventDefault();native_el('query').focus();native_el('query').select();return;}
  if(event.altKey&&key==='ArrowLeft'){event.preventDefault();native_step(-1);return;}
  if(event.altKey&&key==='ArrowRight'){event.preventDefault();native_step(1);return;}
  if(key==='F2'&&event.shiftKey){event.preventDefault();native_command('stop');return;}
  if(key==='F2'&&native_data){event.preventDefault();native_toggle();return;}
  if(key==='F9'){event.preventDefault();native_command('resume');return;}
  if(key==='F12'){event.preventDefault();native_command('pause');return;}
  if(key==='F7'){event.preventDefault();native_command('hook');return;}
  if(key===' '&&native_data){event.preventDefault();native_panel('patch');}
});
function native_toggle(){
  native_command(native_breaks[native_data.entry]?'stop':'hook');
}
function native_assemble(source,address){
  const lines=source.toLowerCase().split('\n').flatMap((text,i)=>text.split(';').map(s=>({line:s.trim(),number:i+1}))).filter(item=>item.line);
  const numbers=[];
  if(!lines.length||lines.length>8)throw Error('Use 1 to 8 instructions');
  const labels=new Map();
  const instructions=[];
  for(let {line,number} of lines){
    const label=line.match(/^([a-z_]\w*):\s*/);
    if(label){
      if(labels.has(label[1]))throw Error('Line '+number+' - duplicate label');
      labels.set(label[1],BigInt(address)+BigInt(instructions.length*4));
      line=line.slice(label[0].length);
    }
    if(line){instructions.push(line);numbers.push(number)}
  }
  if(!instructions.length)throw Error('Missing instructions');
  return instructions.map((line,index)=>{
    const fail=(reason='Unsupported instruction or operand')=>{throw Error('Line '+numbers[index]+' - '+reason+' · '+line)};
    const [op,...args]=line.replace(/^(\S+)\s+/,'$1,').split(/\s*,\s*/);
    const count=n=>{if(args.length!==n)fail('Expected '+n+' operands')};
    const num=(s,max)=>{
      if(!/^#?(?:0x[\da-f]+|\d+)$/.test(s))fail();
      const n=Number(s.replace('#',''));
      if(n>max)fail('Immediate exceeds '+max);
      return n;
    };
    const reg=(s,w=args[0]?.[0])=>{
      if(!/^[xw](?:[12]?\d|30|zr)$/.test(s)||s[0]!==w)fail('Expected a '+w+' register');
      return s.endsWith('zr')?31:Number(s.slice(1));
    };
    const branch=(s,bits)=>{
      const dest=labels.get(s)??(/^0x[\da-f]+$/.test(s)?BigInt(s):fail());
      const delta=dest-BigInt(address)-BigInt(index*4);
      if(delta%4n)fail('Unaligned target');
      if(BigInt.asIntN(bits,delta/4n)!==delta/4n)fail('Branch out of range');
      return Number(BigInt.asUintN(bits,delta/4n));
    };
    const wide=args[0]?.[0]==='x'||args[0]==='sp'?0x80000000:0;
    let word;
    if(op==='nop'){count(0);word=0xd503201f}
    else if(['br','blr','ret'].includes(op)){
      if(op==='ret'&&!args.length)args.push('x30');
      if(args[0]==='xzr')fail();
      count(1);word=({br:0xd61f0000,blr:0xd63f0000,ret:0xd65f0000})[op]|reg(args[0],'x')<<5;
    }else if(op==='b'||op==='bl'){count(1);word=(op==='bl'?0x94000000:0x14000000)|branch(args[0],26)}
    else if(op.startsWith('b.')){
      const cond='eq ne cs cc mi pl vs vc hi ls ge lt gt le al nv'.split(' ').indexOf(op.slice(2));
      count(1);if(cond<0)fail();
      word=0x54000000|branch(args[0],19)<<5|cond;
    }else if(op==='cbz'||op==='cbnz'){
      count(2);word=wide|(op==='cbz'?0x34000000:0x35000000)|branch(args[1],19)<<5|reg(args[0]);
    }else if(op==='tbz'||op==='tbnz'){
      count(3);
      const bit=num(args[1],wide?63:31);
      word=(op==='tbz'?0x36000000:0x37000000)|(bit&32)<<26|(bit&31)<<19|branch(args[2],14)<<5|reg(args[0]);
    }else if(['fadd','fsub','fmul','fdiv'].includes(op)){
      count(3);
      const fp=s=>{
        if(!/^[sd](?:[12]?\d|3[01])$/.test(s)||s[0]!==args[0][0])fail();
        return Number(s.slice(1));
      };
      word=({fadd:0x1e202800,fsub:0x1e203800,fmul:0x1e200800,fdiv:0x1e201800})[op]|
        (args[0][0]==='d'?1<<22:0)|fp(args[2])<<16|fp(args[1])<<5|fp(args[0]);
    }else if(['madd','msub','mul','mneg'].includes(op)){
      if(op==='mul'||op==='mneg'){
        count(3);
        args.push(wide?'xzr':'wzr');
      }
      count(4);
      word=wide|0x1b000000|(op==='msub'||op==='mneg'?1<<15:0)|reg(args[2])<<16|reg(args[3])<<10|reg(args[1])<<5|reg(args[0]);
    }else if(op==='csel'){
      count(4);
      const cond='eq ne cs cc mi pl vs vc hi ls ge lt gt le al nv'.split(' ').indexOf(args[3]);
      if(cond<0)fail();
      word=wide|0x1a800000|reg(args[2])<<16|cond<<12|reg(args[1])<<5|reg(args[0]);
    }else if(op==='stp'||op==='ldp'){
      const mem=args.slice(2).join(',').match(/^\[(sp|x\d+)(?:,#?(-?\d+))?\](!|,#?-?\d+)?$/);
      if(!mem||mem[2]&&mem[3]?.startsWith(',')||!mem[2]&&mem[3]==='!')fail();
      const mode=mem[3]==='!'?3:mem[3]?1:2;
      const base=mem[1]==='sp'?31:reg(mem[1],'x');
      const scaled=Number(mem[2]||mem[3]?.replace(/^,#?/,'')||0)/(wide?8:4);
      if(!Number.isInteger(scaled)||scaled< -64||scaled>63)fail();
      const first=reg(args[0]),second=reg(args[1]);
      if(mode!==2&&base!==31&&(base===first||base===second)||op==='ldp'&&first===second)fail();
      word=wide|0x28000000|mode<<23|(op==='ldp'?1<<22:0)|(scaled&127)<<15|second<<10|base<<5|first;
    }else if(['ldur','stur','ldurb','sturb','ldurh','sturh'].includes(op)){
      const mem=args.slice(1).join(',').match(/^\[(sp|x\d+)(?:,#?(-?\d+))?\]$/);
      if(!mem||wide&&op.length>4)fail();
      const size=op.endsWith('b')?0:op.endsWith('h')?1:wide?3:2;
      const off=Number(mem[2]||0);
      if(off< -256||off>255)fail();
      word=0x38000000|size<<30|(op.startsWith('l')?1<<22:0)|(off&511)<<12|(mem[1]==='sp'?31:reg(mem[1],'x'))<<5|reg(args[0]);
    }else if(op==='mov'&&/^[wx]/.test(args[1])){
      count(2);word=wide|0x2a0003e0|reg(args[1])<<16|reg(args[0]);
    }else if(['mov','movz','movn','movk'].includes(op)){
      if(args.length===3&&op!=='mov'&&/^lsl #(?:0|16|32|48)$/.test(args[2])){
        const shift=num(args.pop().slice(4),wide?48:16);
        word=shift/16<<21;
      }else word=0;
      count(2);word|=wide|({mov:0x52800000,movz:0x52800000,movn:0x12800000,movk:0x72800000})[op]|num(args[1],65535)<<5|reg(args[0]);
    }else if(['add','sub','adds','subs','cmp','cmn','and','orr','eor'].includes(op)){
      const cmp=op==='cmp'||op==='cmn';
      if(cmp)args.unshift(wide?'xzr':'wzr');
      count(3);
      const logical=['and','orr','eor'].indexOf(op);
      const imm=!/^[wx]/.test(args[2]);
      if(logical>=0&&imm)fail();
      const flags=cmp||op.endsWith('s');
      const operand=(s,allow)=>allow&&s===(wide?'sp':'wsp')?31:reg(s);
      if(imm&&(args[1].endsWith('zr')||(!flags&&args[0].endsWith('zr'))))fail();
      word=wide|(logical>=0?0x0a000000|logical<<29:(imm?0x11000000:0x0b000000)|(op.startsWith('sub')||op==='cmp'?0x40000000:0)|(flags?0x20000000:0))|
        (imm?num(args[2],4095)<<10:reg(args[2])<<16)|operand(args[1],imm)<<5|operand(args[0],imm&&!flags);
    }else if(['ldr','str','ldrb','strb','ldrh','strh'].includes(op)){
      const mem=args.slice(1).join(',').match(/^\[(sp|x\d+)(?:,(#?(?:0x[\da-f]+|\d+)))?\]$/);
      if(!mem||wide&&op.length>3)fail();
      const size=op.endsWith('b')?0:op.endsWith('h')?1:wide?3:2;
      const off=num(mem[2]||'0',4095<<size);
      if(off%(1<<size))fail();
      word=0x39000000|size<<30|(op.startsWith('l')?1<<22:0)|(off>>size)<<10|(mem[1]==='sp'?31:reg(mem[1],'x'))<<5|reg(args[0]);
    }else fail();
    return [0,8,16,24].map(bit=>((word>>>bit)&255).toString(16).padStart(2,'0')).join(' ');
  }).join(' ').toUpperCase();
}
function native_preview(apply=true){
  const asm=native_el('asm'),out=native_el('preview_result'),at=native_el('patch_at').value;
  native_el('patch_hex').value='';
  asm.removeAttribute('aria-invalid');
  asm.style.backgroundImage='';
  out.textContent='';
  if(!asm.value.trim())return;
  try{
    if(!/^0x[\da-f]+$/i.test(at)||BigInt(at)%4n)throw Error('Select an aligned row');
    const bytes=native_assemble(asm.value,at);
    const words=bytes.match(/(?:[\dA-F]{2} ){3}[\dA-F]{2}/g);
    const rows=native_data?.rows||[];
    const first=rows.findIndex(row=>BigInt(row.address)===BigInt(at));
    if(first<0||first+words.length>rows.length)throw Error('Preview requires all rows on this page');
    out.textContent='Original       New\n'+words.map((word,i)=>rows[first+i].bytes+'    '+word).join('\n');
    if(apply)native_el('patch_hex').value=bytes;
  }catch(error){
    out.textContent=error.message;
    asm.setAttribute('aria-invalid','true');
    const line=Number(/^Line (\d+)/.exec(error.message)?.[1]);
    if(line){
      asm.style.lineHeight='20px';
      asm.style.backgroundOrigin='content-box';
      asm.style.backgroundAttachment='local';
      const y=(line-1)*20;
      asm.style.backgroundImage='linear-gradient(transparent '+y+'px,#ff554433 '+y+'px '+(y+20)+'px,transparent '+(y+20)+'px)';
    }
  }
}
function native_paint(text){
  const parts=/(^[a-z][\w.]*)|("(?:\\.|[^"\\])*")|([\w.$<>]+::[\w.$<>]+)|(\b(?:[xwvqdshb]\d{1,2}|w?sp|xzr|wzr|lr|fp)\b)|(\b0x[\da-f]+\b)|(#-?(?:0x[\da-f]+|\d+))/gi;
  let out='',last=0;
  for(const m of text.matchAll(parts)){
    const color=m[1]?'#c792ea':m[2]?'var(--str)':m[3]?'var(--mth)':m[4]?'#82aaff':m[5]?'#72d5d0':'#f78c6c';
    out+=esc(text.slice(last,m.index))+'<span style="color:'+color+'">'+esc(m[0])+'</span>';
    last=m.index+m[0].length;
  }
  return out+esc(text.slice(last));
}

let native_breaks={},native_paused='';
function native_render(extra_rows){
  const data=native_data;
  if(!data)return;
  const hex=native_el('hex').checked;
  native_el('rows').classList.toggle('native_dump',hex);
  const copy=value=>'<button class="btn" title="Click to copy" onclick="native_copy(this)">'+esc(value)+'</button>';
  const page=(address,label)=>address?'<button class="btn" onclick="native_open(\''+address+'\')">'+label+'</button>':'';
  const rows=extra_rows||data.rows;
  const notes=native_read_notes(rows);
  const pages=data.previous?page(data.entry,'↑ Method entry'):'';
  const header=pages+'<table style="white-space:nowrap;text-align:left;border-spacing:6px 2px"><thead><tr><th></th><th>Address</th><th>RVA</th><th>Bytes</th>'+(hex?'':'<th>Instruction</th><th>Comment</th>')+'</tr></thead><tbody>';
  const body=rows.map(r=>{
    const target=r.target?page(r.target,'<span style="color:var(--mth)">'+(BigInt(r.target)<BigInt(r.address)?'↑ ':'↓ ')+esc(r.note)+'</span>'):'';
    const note=r.field?'<span style="color:#efcc83" title="Possible receiver field">this.'+esc(r.field)+'?</span>':r.literal?native_paint(JSON.stringify(r.literal)):target;
    const dot=r.address===data.entry?'<button class="btn native_bp" title="Toggle entry breakpoint (F2)" onclick="native_toggle()">'+(native_breaks[r.address]?'●':'○')+'</button>':'';
    const op=(r.instruction||'').split(/\s/)[0];
    const kind=/^bl[r]?$/.test(op)?'native_call':/^(ret|retaa|retab)$/.test(op)?'native_ret':op==='nop'?'native_nop':r.target||/^(b|br|cbz|cbnz|tbz|tbnz|b\.\w+)$/.test(op)?'native_jump':'';
    const selected=r.address===native_el('patch_at').value?' native_selected':'';
    const hit=r.address===native_paused?' native_hit':'';
    const first=r.address===data.entry?' native_entry':'';
    return '<tr class="'+(selected+hit+first+(r.changed?' native_changed':'')).trim()+'" data-address="'+r.address+'"><td>'+dot+'</td><td>'+copy(r.address)+'</td><td>'+copy(r.offset)+'</td><td>'+esc(r.bytes)+'</td>'+(hex?'':'<td class="'+kind+'">'+native_paint(r.instruction)+'</td><td>'+note+' '+esc(notes[r.offset]||'')+'</td>')+'</tr>';
  }).join('');
  if(extra_rows)native_el('rows').querySelector('tbody').insertAdjacentHTML('beforeend',body);
  else native_el('rows').innerHTML=header+body+'</tbody></table>';
  if(data.next&&(!data.loading||extra_rows))load_near_end(native_el('rows'),()=>native_more(data));
  if(native_el('find').value)native_filter();
}
function load_near_end(container,load){
  container.lastElementChild?.matches('.more_rows')&&container.lastElementChild.remove();
  const marker=document.createElement('button');
  marker.className='btn more_rows';
  marker.textContent='Load more';
  container.append(marker);
  let busy=false;
  const observer=new IntersectionObserver(entries=>{
    if(entries.some(entry=>entry.isIntersecting))marker.click();
  },{rootMargin:'280px'});
  marker.onclick=async()=>{
    if(busy||!marker.isConnected)return;
    busy=true;
    observer.disconnect();
    marker.textContent='Loading…';
    try{await load();marker.remove()}
    catch(error){busy=false;marker.textContent='Retry · '+error.message}
  };
  observer.observe(marker);
}
async function native_more(data){
  if(native_data!==data||!data.next||data.loading)return;
  const address=data.next;
  data.loading=true;
  try{
    const page=await ue_api('native?'+new URLSearchParams({action:'disasm',q:address,offset:0}));
    if(native_data!==data)return;
    if(!page.rows?.length||page.entry!==data.entry||page.next===address)throw Error('Method changed');
    data.rows.push(...page.rows);
    data.next=page.next;
    native_render(page.rows);
  }finally{data.loading=false}
}
async function native_copy(button){
  try{await navigator.clipboard.writeText(button.textContent)}catch{manual_copy('Copy',button.textContent)}
}
async function native_fetch(q,action,offset){
  clearTimeout(native_timer);
  ++native_epoch;
  const id=++native_id,status=document.getElementById('native_status');
  native_abort();
  native_panel('');
  native_el('find').value='';
  native_data=null;
  native_methods=null;
  native_active_view(action==='list'?'methods':'cpu');
  native_el('pseudo').hidden=true;
  document.getElementById('native_name').textContent='';
  document.getElementById('native_capture').textContent='';
  document.getElementById('native_rows').replaceChildren();
  status.textContent='Loading methods...';
  for(let tries=0;tries<40&&id===native_id;tries++){
    const data=await fetch('/api/native?'+new URLSearchParams({q,action,offset}),{cache:'no-store'}).then(r=>r.ok?r.json():null).catch(()=>null);
    if(id!==native_id)return;
    if(data?.pending){await new Promise(r=>setTimeout(r,500));continue}
    if(!data||data.error){status.textContent=data?.error||'Native unavailable';return}
    return data;
  }
  if(id===native_id)status.textContent='Still indexing. Retry shortly.';
}
async function native_open(value,index=-1){
  document.getElementById('callsMethodsModal')?.classList.remove('open');
  switch_tab('native');
  document.getElementById('native_query').value=value;
  const data=await native_fetch(value.trim(),'disasm',0);
  if(!data)return;
  if(index<0){
    native_history.splice(native_index+1);
    native_history.push(data.address);
    if(native_history.length>100)native_history.shift();
    native_index=native_history.length-1;
  }else native_index=index;
  native_data=data;
  native_el('pseudo').hidden=!data.rewind;
  if(window.matchMedia('(min-width: 1100px)').matches)native_panel('debug','cpu');
  native_el('rows').scrollTop=0;
  native_el('rows').scrollLeft=0;
  native_el('patch_at').value=data.address;
  native_preview(false);
  native_el('patch_hex').value='';
  document.getElementById('native_name').textContent=data.name+'+'+data.delta;
  document.getElementById('native_status').textContent=data.name+'+'+data.delta+' · '+data.address+' · RVA '+data.offset+' · '+data.size+' bytes to next entry or mapping end';
  native_title();
  native_render();
  native_refresh();
}
let native_methods=null;
function native_method_rows(){
  const state=native_methods;
  if(!state)return;
  const out=native_el('rows'),rows=state.matches;
  const height=matchMedia('(pointer:coarse),(max-width:680px)').matches?46:34;
  const start=Math.max(0,Math.floor(out.scrollTop/height)-12);
  const end=Math.min(rows.length,start+Math.ceil(out.clientHeight/height)+24);
  const batch=state.batch;
  batch.style.paddingTop=start*height+'px';
  batch.style.paddingBottom=Math.max(0,rows.length-end)*height+'px';
  batch.style.setProperty('--method-height',height+'px');
  batch.innerHTML=rows.slice(start,end).map(item=>'<button class="btn" data-address="'+esc(item.address)+'" onclick="native_open(this.dataset.address)"><span>'+esc(item.address)+'</span>'+esc(item.name)+'</button>').join('');
  if(!rows.length)batch.textContent='No matches in loaded methods. Use Game analysis to search the index.';
  native_el('status').textContent='libil2cpp.so · '+rows.length+' of '+state.items.length+' loaded methods';
  if(!native_el('find').value&&state.next&&!state.busy&&out.clientHeight&&out.scrollTop+out.clientHeight+280>=rows.length*height){
    native_list(state.next);
  }
}
let native_frame=0;
function native_schedule_rows(){
  if(!native_methods||native_frame)return;
  native_frame=requestAnimationFrame(()=>{native_frame=0;native_method_rows()});
}
native_el('rows').addEventListener('scroll',native_schedule_rows,{passive:true});
if(typeof ResizeObserver!=='undefined')new ResizeObserver(native_schedule_rows).observe(native_el('rows'));
async function native_list(offset){
  const out=native_el('rows');
  if(!offset){
    const data=await native_fetch('','list',0);
    if(!data)return;
    const batch=document.createElement('div');
    batch.className='method_batch';
    out.replaceChildren(batch);
    out.scrollTop=0;
    out.scrollLeft=0;
    native_methods={batch,items:[],busy:false,next:0};
    native_add_methods(data);
    return;
  }
  const state=native_methods;
  if(!state||state.busy)return;
  state.busy=true;
  try{
    const data=await ue_api('native?'+new URLSearchParams({action:'list',q:'',offset}));
    if(state!==native_methods)return;
    if(data.next&&data.next<=offset)throw Error('Index did not advance');
    state.busy=false;
    native_add_methods(data);
  }catch(error){
    if(state!==native_methods)return;
    state.busy=false;
    state.next=0;
    const retry=document.createElement('button');
    retry.className='btn more_rows';
    retry.textContent='Retry · '+error.message;
    retry.onclick=()=>{retry.remove();native_list(offset)};
    out.append(retry);
  }
}
function native_add_methods(data){
  const state=native_methods;
  for(const item of data.items){
    item.search=(item.address+' '+item.name).toLowerCase();
    state.items.push(item);
  }
  state.next=data.next;
  if(native_el('find').value)native_filter();
  else{state.matches=state.items;native_method_rows()}
}
async function native_game(){
  native_abort();
  native_panel('analysis','game');
  const job=native_job,out=native_el('result'),classes=new Map(),items=[];
  const status=document.createElement('p');
  out.append(status);
  let offset=0,retries=0;
  try{
    while(items.length<200000){
      status.textContent='Indexing libil2cpp.so · '+items.length+' entries · '+classes.size+' types';
      const response=await fetch('/api/native?'+new URLSearchParams({action:'list',q:'',offset}),{cache:'no-store'});
      const page=await response.json();
      if(job!==native_job)return;
      if(page.pending&&retries++<40){await new Promise(resolve=>setTimeout(resolve,500));if(job!==native_job)return;continue}
      if(!response.ok||page.error||!Array.isArray(page.items))throw Error(page.error||'Index unavailable');
      for(const item of page.items){
        const type=item.name.split('::')[0];
        classes.set(type,(classes.get(type)||0)+1);
        items.push(item);
      }
      if(page.next&&page.next<=offset)throw Error('Index did not advance');
      offset=page.next;
      if(!offset)break;
    }
    status.textContent=items.length+' indexed methods · '+classes.size+' types'+(offset?' · partial, 200k limit':'');
    const search=document.createElement('input'),results=document.createElement('div'),groups=document.createElement('select');
    search.className=groups.className='inp';
    search.placeholder='Filter type, method or address';
    groups.add(new Option('All types',''));
    for(const [name,count] of [...classes].sort((a,b)=>b[1]-a[1]).slice(0,50))groups.add(new Option(name+' ('+count+')',name+'::'));
    out.append(groups,search,results);
    let timer;
    let matches=[];
    function show(start=0){
      const query=search.value.toLowerCase();
      if(!start)matches=items.filter(item=>item.name.startsWith(groups.value)&&(!query||(item.name+' '+item.address).toLowerCase().includes(query)));
      if(!start)results.replaceChildren();
      function add(label,handler){
        const button=document.createElement('button');
        button.className='btn';
        button.textContent=label;
        button.onclick=handler;
        results.append(button);
      }
      if(!start)results.append(matches.length+' results');
      for(const item of matches.slice(start,start+50)){
        results.append(document.createElement('br'));
        add(item.address+'  '+item.name,()=>native_open(item.address));
      }
      if(start+50<matches.length)load_near_end(results,()=>show(start+50));
    }
    search.oninput=()=>{clearTimeout(timer);timer=setTimeout(()=>show(),160)};
    groups.onchange=()=>show();
    show();
  }catch(error){if(job===native_job)status.textContent=error.message}
}
async function native_snippet(button){
  const next=button.nextElementSibling;
  if(next?.classList.contains('native_snippet')){next.remove();return}
  const out=document.createElement('span');
  out.className='native_snippet';
  out.textContent='Loading ARM64…';
  button.after(out);
  try{
    const response=await fetch('/api/native?'+new URLSearchParams({action:'disasm',q:button.dataset.address,offset:0}),{cache:'no-store'});
    const data=await response.json();
    if(!response.ok||!data.rows?.length)throw Error(data.error||'No instructions');
    out.textContent=data.rows.slice(0,8).map(row=>row.address+'  RVA '+row.offset+'  '+row.instruction+(row.literal?'  '+JSON.stringify(row.literal):row.note?'  '+row.note:'')).join('\n');
  }catch(error){out.textContent=error.message}
}
function switch_tab(id){
  if(id!=='native'&&document.getElementById('pnl-native')?.classList.contains('active')){native_abort();native_panel('')}
  if(!select_tab(id))return;
  if(id==='native'&&native_data)native_refresh(true);
  if(id==='code'||id==='inst'||id==='ctrl')init();
  if(id==='signal')signal_enter();
  else if(signal_active)signal_exit(true);
  if(id==='loops')refresh_loops_ui();
  if(id==='calls')calls_on_show();
  if(id==='scanner')scan_sync_controls();
  if(id==='inst')load_instances();
  if(id==='lua')ws_on_show();
  if(id==='ftrack')ftrack_on_show();
  if(id==='mgr')mgr_on_show();
  if(id==='info')runtime_info_refresh();
}

let runtime_info_request=0;
let runtime_info_loaded=false;
let runtime_info_methods=[];
function runtime_info_render(){
  const query=document.getElementById('runtime-info-filter').value.trim().toLowerCase();
  const matches=query?runtime_info_methods.filter(method=>method.search_text.includes(query)):runtime_info_methods;
  const out=document.getElementById('runtime-info-methods');
  document.getElementById('runtime-info-count').textContent=matches.length+' of '+runtime_info_methods.length+' mapped methods';
  append_batches(out,matches,items=>{
  const rows=document.createDocumentFragment();
  for(const method of items){
    const row=document.createElement('div'),original=document.createElement('span'),runtime=document.createElement('span');
    row.className='runtime_info_row';
    original.textContent=method.original;runtime.textContent=method.runtime;
    row.append(original,runtime);rows.append(row);
  }
  if(!matches.length)rows.append(query?'No matching method names.':'No renamed-method map is available for this build.');
  out.append(rows);
  });
}
async function runtime_info_refresh(){
  const request=++runtime_info_request;
  const status=document.getElementById('runtime-info-status');
  status.textContent=runtime_info_loaded?'Refreshing runtime information. Showing the last loaded data.':'Loading runtime information…';
  try{
    const response=await fetch('/api/ws/runtime_info',{cache:'no-store'});
    let data;
    try{data=await response.json();}
    catch{throw Error(response.ok?'Invalid runtime response':'HTTP '+response.status+' returned a non-JSON response');}
    if(request!==runtime_info_request)return;
    if(!response.ok||data?.error)throw Error(data?.error||'HTTP '+response.status);
    if(!data||typeof data!=='object'||Array.isArray(data))throw Error('Invalid runtime response');
    const methods=Array.isArray(data.renamed_methods)?data.renamed_methods:[];
    for(const method of methods)if(!method||typeof method.original!=='string'||typeof method.runtime!=='string')throw Error('Invalid renamed-method map');
    runtime_info_methods=methods.map(method=>({...method,search_text:(method.original+' '+method.runtime).toLowerCase()}));

    document.getElementById('runtime-info-unity').textContent=data.unity_version||'Unavailable';
    document.getElementById('runtime-info-luabnm').textContent=data.luabnm_version||'Unavailable';
    document.getElementById('runtime-info-variant').textContent=data.unity_variant||'Unavailable';
    runtime_info_render();
    runtime_info_loaded=true;
    status.textContent='Loaded from the running native build.';
  }catch(error){
    if(request!==runtime_info_request)return;
    status.textContent=(runtime_info_loaded?'Refresh failed. Showing stale runtime information: ':'Runtime information unavailable: ')+error.message;
  }
}

const signal_stage=document.getElementById('signal-stage');
if(signal_stage){
  signal_stage.addEventListener('mousemove',signal_mousemove);
  signal_stage.addEventListener('mousedown',signal_mousedown);
  signal_stage.addEventListener('mouseup',signal_mouseup);
  signal_stage.addEventListener('wheel',signal_wheel,{passive:false});
  signal_stage.addEventListener('contextmenu',signal_contextmenu);
  window.addEventListener('mouseup',event=>{if(signal_active&&!signal_stage.contains(event.target))signal_mouseup(event);},true);
  signal_stage.addEventListener('click',event=>{if(event.target.closest('.signal-hud'))return;signal_stage.focus({preventScroll:true});if(signal_active&&signal_mode==='locked'&&document.pointerLockElement!==signal_stage)signal_request_pointer_lock();});
}


function do_search(e){
  if(e.key!=='Enter')return;
  let q=document.getElementById('gSearch').value.trim();
  document.getElementById('msearch-q').value=q;
  document.getElementById('msearch-path').value='';
  side_tab('search');
  toggle_sidebar(true);
  ms_run();
}

function calls_download(){
  const rows=calls_visible();
  if(!rows.length)return notice('No visible calls to download.');
  const origin=calls_time_origin??calls_items[0]?.t??0;
  const data=rows.map(r=>({sequence:r.s,elapsedMs:r.t-origin,methodId:r.m,thread:r.th,
    assembly:r.assembly,class:r.c,method:r.f,receiver:r.i,arguments:r.a,callers:r.cb}));
  calls_save_json(data,'calls');
}
function calls_save_json(data,name){
  const link=document.createElement('a');
  link.href=URL.createObjectURL(new Blob([JSON.stringify(data,null,2)],{type:'application/json'}));
  link.download=name+'-'+Date.now()+'.json';
  link.click();
  setTimeout(()=>URL.revokeObjectURL(link.href),30000);
}
async function calls_read_detail(url){
  const controller=new AbortController();
  const timer=setTimeout(()=>controller.abort(),8000);
  try{
    const reply=await fetch(url,{cache:'no-store',signal:controller.signal});
    return reply.ok?await reply.json():null;
  }catch{return null}finally{clearTimeout(timer)}
}
async function calls_export_details(button){
  if(button.disabled)return;
  button.disabled=true;
  const label=button.textContent;
  button.textContent='Collecting…';
  try{
    const start=await calls_read_detail('/api/calls/status');
    const [active,reasons]=await Promise.all([calls_read_detail('/api/calls/methods'),calls_read_detail('/api/calls/reasons?export=1')]);
    const end=await calls_read_detail('/api/calls/status');
    const consistent=!!end&&[start,active].every(s=>s&&s.session===end.session&&s.generation===end.generation);
    const methods=active?.methods?.map(({id,c,f,n,recorded,filtered,stride,muted,d,i,method_limit,global_limit,lock_busy,slow,errors,last_seq,last_hit_ms,last_thread,ignored_hits,paused_hits,stale_hits})=>({
      id,method:c+'::'+f,hits:n,recorded,filtered,stride,muted,dropped:d,ignored:i,method_limit,global_limit,lock_busy,slow,errors,last_seq,last_hit_ms,last_thread,ignored_hits,paused_hits,stale_hits
    }));
    calls_download_diagnostics({
      capture_status:end||calls_last_status,capture_status_stale:!end,
      detail_consistent:consistent,detail_complete:consistent&&Array.isArray(methods)&&methods.length===active.total&&!!reasons&&reasons.rows?.length===reasons.matches&&!reasons.evicted,
      method_total:active?.total??null,methods:methods||null,refusal_total:reasons?.matches??null,
      refusals:reasons?.rows||null,refusals_evicted:reasons?.evicted??null,
      browser_same_generation:!!end&&end.session===calls_log_session&&end.generation===calls_log_generation
    });
  }finally{button.disabled=false;button.textContent=label}
}
function calls_download_diagnostics(details={}){
  const visible=calls_visible().length;
  calls_save_json({
    coverage:'Partial watched-method trace. Missing recorded sequence positions do not measure uncaptured method executions.',
    server_log_stale:calls_log_stale,capture_status_stale:calls_status_stale,capture_status:calls_last_status,
    session:calls_log_session,generation:calls_log_generation,cursor:calls_seq,latest:calls_log_latest,
    retained:calls_log_retained,unavailable_record_positions:calls_log_gaps,
    browser_rows:calls_items.length,visible_rows:visible,filter_hidden_rows:Math.max(0,calls_items.length+calls_latest_archive().length-visible),
    older_method_samples:calls_latest_archive().length,
    browser_evicted_rows:calls_ui_evicted,browser_removed_rows:calls_ui_removed,
    filter_active:!!document.getElementById('calls-filter').value,...details
  },'calls-diagnostics');
}
function calls_quote(text){
  return '"'+String(text).replace(/[\x00-\x1f"\\]/g,c=>c==='"'||c==='\\'?'\\'+c:'\\'+String(c.charCodeAt(0)).padStart(3,'0'))+'"';
}
function calls_script(row,values,self){
  if(row.blocked||!row.schema||!row.assembly||!row.owner)throw Error(row.blocked||'Record this call again with the updated build.');
  const q=calls_quote, lines=['do','  assert(is_main_thread(), "Run on the Unity main thread")',
    '  local class = find_class('+q(row.owner)+', '+q(row.assembly)+')'];
  function captured(slot){
    if(!row.refs?.includes(slot)||!row.session||!Number.isSafeInteger(row.s))return null;
    return 'recorded_object('+q(row.session)+', '+row.s+', '+slot+')';
  }
  const portable=!!row.sceneNames;
  const inputs=[];
  let helper=false;
  function lookup(type,slot){
    if(!helper){
      helper=true;
      lines.push('  scene.invalidate_cache()',
        '  local function unique(t, name)',
        '    local found',
        '    for _, obj in ipairs(scene.find_objects_of_type_all(t)) do',
        '      if obj and obj:is_valid() and (not name or obj.name == name) then',
        '        assert(not found, "Multiple matches for "..(name or t.full_name)..". Choose a unique object name.")',
        '        found = obj',
        '      end',
        '    end',
        '    return assert(found, "No loaded object for "..(name or t.full_name))',
        '  end');
    }
    const name=row.sceneNames[slot];
    return 'unique('+type+', '+(name?q(name):'nil')+')';
  }
  let live=false;
  function object(type,addr){
    if(!/^0x[0-9a-f]+$/i.test(addr))throw Error('Choose a live '+type+' instance.');
    if(!live){
      live=true;
      lines.push('  scene.invalidate_cache()','  local function live(t, address)',
        '    for _, obj in ipairs(t:find_objects()) do',
        '      if obj:is_valid() and hex(obj.addr) == address then return obj end',
        '    end','    if scene.find_objects_of_type_all then',
        '      for _, obj in ipairs(scene.find_objects_of_type_all(t)) do',
        '        if obj and obj:is_valid() and hex(obj.addr) == address then return obj end',
        '      end',
        '    end',
        '    error("Instance unavailable. Record again or use Edited Recall.")','  end');
    }
    return 'live('+type+', '+q('0x'+addr.slice(2).toUpperCase())+')';
  }
  const receiver=row.st?null:portable?lookup('class',0):((self===row.i&&captured(0))||object('class',self));
  const args=row.schema.map((p,n)=>{
    const raw=values[n],label='Argument '+(n+1)+' ('+p.type+')';
    if(raw==null||raw==='')throw Error(label+' was not fully captured. Enter a replacement.');
    const text=raw.trim();
    const invalid=()=>{throw Error('Invalid '+label)};
    if(text==='null'&&['object','string'].includes(p.editor))return 'nil';
    if(p.editor==='string'){
      let value;
      try{value=JSON.parse(text)}catch{throw Error(label+' needs a quoted string or null.')}
      if(typeof value!=='string'||value.includes('\0'))invalid();
      return q(value);
    }
    if(p.editor==='object'){
      if(portable){
        if(p.assembly)return lookup('find_class('+q(p.type)+', '+q(p.assembly)+')',n+1);
        const arg='arg'+(n+1);
        inputs.push(arg);
        lines.push('  assert('+arg+' and '+arg+':is_valid(), '+q('Supply a live '+p.type+' for '+arg)+')');
        return arg;
      }
      if(raw===row.values?.[n]&&captured(n+1))return captured(n+1);
      if(!p.assembly)throw Error(label+' needs a recorded managed reference. Record the call again.');
      return object('find_class('+q(p.type)+', '+q(p.assembly)+')',text.split('@').pop());
    }
    if(p.editor==='bool'){if(!['true','false'].includes(text))invalid();return text}
    function number(x){
      if(!/^-?(?:\d+\.?\d*|\.\d+)(?:[eE][+-]?\d+)?$/.test(x)||!Number.isFinite(Number(x)))invalid();
      if((p.size===4||p.editor==='vector')&&!Number.isFinite(Math.fround(Number(x))))invalid();
      return x;
    }
    if(p.editor==='vector'){
      const v=text.replace(/^\(|\)$/g,'').split(',').map(s=>number(s.trim()));
      if(v.length!==p.components)invalid();
      const ctor=p.type==='UnityEngine.Color'?'color':p.type==='UnityEngine.Quaternion'?'quat':'vec'+p.components;
      return ctor+'('+v.join(', ')+')';
    }
    if(p.editor==='int'||p.editor==='uint'){
      const limit=2**(p.size*8-(p.editor==='int'?1:0));
      if(!/^-?\d+$/.test(text)||!Number.isSafeInteger(Number(text))||Number(text)<(p.editor==='int'?-limit:0)||Number(text)>=limit)invalid();
      return text;
    }
    if(p.editor==='number')return number(text);
    invalid();
  });
  const sig=row.schema.map(p=>p.type).join(',');
  lines.push('  local method = class:get_method('+q(row.f)+', '+q(sig)+')',
             '  assert(method and method:is_valid(), "Method unavailable")');
  if(receiver)lines.push('  method:set_instance('+receiver+')');
  const invocation='method('+args.join(', ')+')';
  if(row.void)lines.push('  '+invocation,'  print("Call completed")');
  else lines.push('  local result = '+invocation,'  print("Returned", result)');
  lines.push('end');
  if(inputs.length){
    lines[0]='local function replay('+inputs.join(', ')+')';
    lines.push('-- Pass the managed references from your current session.',
               '-- replay('+inputs.join(', ')+')');
  }
  return lines.join('\n');
}
function calls_preview(row,values,self){
  try{
    const code=calls_script(row,values,self);
    return {code,warning:code.startsWith('local function replay(')?'Non-scene references must be passed to replay.':''};
  }
  catch(e){
    const q=calls_quote;
    const sig=(row.schema||[]).map(p=>p.type).join(',');
    const lines=['-- Incomplete recording. Resolve missing values before running.',
      'local class = find_class('+q(row.owner||row.c||'')+', '+q(row.assembly||'')+')',
      'local method = class:get_method('+q(row.f||'')+', '+q(sig)+')',
      'error('+q(e.message)+')'];
    if(!row.st)lines.push('-- method:set_instance(receiver)');
    (row.schema||[]).forEach((p,i)=>lines.push('-- arg'+(i+1)+' '+q(p.type)+' = '+q(values[i]??'not captured')));
    lines.push('-- method('+(row.schema||[]).map((_,i)=>'arg'+(i+1)).join(', ')+')');
    return {code:lines.join('\n'),warning:e.message};
  }
}
async function calls_scene_preview(row,values,self){
  const sceneNames={},pending=[];
  async function resolve(slot,type,assembly,address){
    if(!type||!assembly||!address)return;
    const dot=type.lastIndexOf('.');
    const query=new URLSearchParams({ns:dot<0?'':type.slice(0,dot),n:type.slice(dot+1),a:assembly,inactive:1});
    try{
      const data=await ws_api('/api/instances?'+query);
      const normalize=x=>String(x).split('@').pop().replace(/^0x/i,'').toLowerCase();
      const entry=data.instances?.find(i=>normalize(i.addr)===normalize(address));
      if(entry?.name)sceneNames[slot]=entry.name;
    }catch{ /* Require a unique loaded instance if no name can be recovered. */ }
  }
  if(!row.st)pending.push(resolve(0,row.owner,row.assembly,self));
  (row.schema||[]).forEach((p,i)=>{
    if(p.editor==='object'&&p.assembly&&values[i]!=='null')pending.push(resolve(i+1,p.type,p.assembly,values[i]));
  });
  await Promise.all(pending);
  return calls_preview({...row,sceneNames},values,self);
}
async function calls_copy(code,clipboard=navigator.clipboard){
  try{await clipboard.writeText(code);return 'Copied LuaBNM script.'}catch{}
  if(!confirm('Clipboard unavailable. Append this script to main.lua as an unsaved draft? Existing text will be kept.'))return 'Copy cancelled.';
  await ws_on_show();
  if(!ws.ready)throw Error('Cannot open workspace.');
  const path='main.lua';
  if(!ws.buf[path]){
    await ws_refresh();
    if(ws.entries.some(e=>e.path===path)){
      await ws_open_file(path);
      if(!ws.buf[path])throw Error('Could not read main.lua. No changes made.');
    }else ws.buf[path]={text:'',dirty:false};
  }
  const b=ws.buf[path];
  b.text+=(b.text?'\n\n':'')+code+'\n';
  b.dirty=true;
  switch_tab('lua');
  await ws_open_file(path);
  return 'Appended to main.lua. Review before saving.';
}
async function calls_action(button,mode){
  const row=button.closest('.calls-row').callData;
  const dialog=document.createElement('dialog');
  dialog.className='call-editor';
  document.body.append(dialog);
  dialog.onclose=()=>dialog.remove();
  function add(tag,text){
    const e=document.createElement(tag);e.textContent=text;dialog.append(e);return e;
  }
  function btn(label,fn){
    const b=add('button',label);b.className='btn';b.onclick=fn;return b;
  }
  add('strong',(row.owner||row.c)+'::'+row.f);
  add('p',row.assembly||'');
  if(mode!=='copy'&&(row.blocked||!row.schema)){
    add('p',row.blocked||'Missing argument metadata. Record this call again.');
    btn('Close',()=>dialog.close());dialog.showModal();return;
  }
  const values=(row.values||[]).slice();
  let self=row.i;
  if(mode==='edit'){
    function field(name,type,value,set,live){
      const label=add('label',name+' · '+type);
      const input=add('input','');input.className='inp';input.value=value??'';
      input.placeholder='Not captured — supply a value';
      label.append(input);
      input.oninput=()=>set(input.value);
      if(live){
        const pick=btn('Choose live object',async()=>{
          pick.disabled=true;
          try{
            const dot=type.lastIndexOf('.');
            const query=new URLSearchParams({ns:dot<0?'':type.slice(0,dot),n:type.slice(dot+1),a:live,inactive:1});
            const data=await ws_api('/api/instances?'+query);
            if(!data.instances?.length)throw Error('No active instances of '+type);
            const select=document.createElement('select');select.className='inp';
            select.add(new Option('Choose instance…',''));
            for(const i of data.instances)select.add(new Option(i.name+' · 0x'+i.addr,'0x'+i.addr));
            select.onchange=()=>{if(select.value){input.value=select.value;input.oninput()}};
            pick.replaceWith(select);
          }catch(e){pick.disabled=false;status.textContent=e.message}
        });
      }
    }
    if(!row.st)field('Receiver',row.owner,self,x=>self=x,row.assembly);
    row.schema.forEach((p,i)=>field('Argument '+(i+1)+(p.editor==='string'?' (quoted or null)':''),p.type,values[i],x=>values[i]=x,p.editor==='object'&&p.assembly));
  }else if(mode==='run'){
    add('p',(row.i||'Static')+' · ('+row.a+')');
  }
  const status=add('p','');
  btn('Close',()=>dialog.close());
  let preview;
  const go=btn(mode==='copy'?'Copy script':'Invoke once',async()=>{
    go.disabled=true;
    try{
      const code=mode==='copy'?preview.value:calls_script(row,values,self);
      if(mode==='copy')status.textContent=await calls_copy(code);
      else{
        status.textContent='Calling on the Unity main thread…';
        const reply=await ws_post('/api/lua/exec',{code});
        status.textContent=reply.output||'No return output. Check the game before retrying.';
      }
    }catch(e){status.textContent=e.message}
    finally{go.disabled=false}
  });
  dialog.showModal();
  if(mode==='copy'){
    go.disabled=true;
    status.textContent='Resolving scene names…';
    const draft=await calls_scene_preview(row,values,self);
    if(!dialog.open)return;
    go.disabled=false;
    status.textContent='';
    preview=add('textarea','');preview.readOnly=true;preview.rows=12;
    preview.value=draft.code;
    if(draft.warning){
      status.textContent=draft.warning+' Template only.';
      go.textContent='Copy template';
    }else{
      if(!row.st)add('p','Scene lookup requires one matching instance. Duplicate names stop the script.');
      go.click();
    }
  }
}

function calls_visible(){
  let q=(document.getElementById('calls-filter').value||'').toLowerCase();
  const archive=calls_latest_archive();
  let items=archive.length?archive.concat(calls_items):calls_items;
  if(q)items=items.filter(item=>{
    if(!calls_search_cache.has(item))calls_search_cache.set(item,((item.c||'')+'::'+(item.f||'')+' '+(item.a||'')+' '+((item.cb||[]).join(' '))+(item.th!=null?' thread '+item.th:'')).toLowerCase());
    return calls_search_cache.get(item).includes(q);
  });
  if(document.getElementById('calls-latest')?.checked){
    const seen=new Set(),latest=[];
    for(let i=items.length-1;i>=0;i--){
      const row=items[i];
      if(seen.has(row.m))continue;
      seen.add(row.m);
      latest.push(row);
    }
    return latest.reverse();
  }
  return items;
}
function calls_detail(button){
  const row=button.closest('.calls-row').callData;
  if(!row)return;
  const dialog=document.getElementById('calls-detail');
  dialog.querySelector('strong').textContent=(row.c||'?')+'::'+(row.f||'?');
  dialog.querySelector('small').textContent=['#'+row.s,row.assembly,row.th!=null?'Thread '+row.th:'',row.i].filter(Boolean).join(' · ');
  const args=row.values?.length&&row.values.every(value=>value!=null)?row.values.map((value,index)=>{
    const type=row.schema?.[index]?.type||'arg '+index;
    return type+'  '+(typeof value==='string'?value:JSON.stringify(value));
  }).join('\n'):row.a;
  dialog.querySelector('pre').textContent=[args||'()',...(row.cb||[]).map(name=>'← '+name)].join('\n');
  dialog.showModal();
}
function calls_render(){
  const items=calls_visible(),q=document.getElementById("calls-filter").value;
  calls_visible_count=items.length;
  calls_refresh_log_summary();
  const t0=calls_time_origin??calls_items[0]?.t??0;
  let out=document.getElementById('calls-log');
  if(!items.length){
    out.onscroll=null;out.paint=null;
    out.innerHTML='<div class="empty-pane">'+(q?'No matching calls.':'No calls yet.')+'</div>';
    return;
  }
  const height=matchMedia("(max-width: 860px)").matches?48:32;
  const follow=document.getElementById('calls-follow');
  let previous_start=-1,previous_end=-1;
  const paint=()=>{
    const start=Math.max(0,Math.min(items.length-1,Math.floor(out.scrollTop/height))-5);
    const end=Math.min(items.length,start+Math.ceil(Math.min(innerHeight,out.clientHeight||600)/height)+12);
    if(start===previous_start&&end===previous_end)return;
    previous_start=start;previous_end=end;
    let h=items.slice(start,end).map(i=>{
    let inst=i.i?` <span style="color:var(--fg-dim)">${esc(i.i)}</span>`:'';
    let cb=(i.cb&&i.cb.length)?`<span class="cr-cb" title="${esc(i.cb.join('\n'))}" onclick="calls_pick_caller(this.dataset.c)" data-c="${esc(i.cb[0])}">&larr; ${esc(i.cb[0])}</span>`:'';
    return `<div class="calls-row"><span class="cr-t" title="${i.th==null?'Capture time':'Thread '+esc(i.th)}">${((i.t-t0)/1000).toFixed(2)}</span><span class="call_content"><span class="cr-c" onclick="calls_show_callers(${i.m})" title="Show callers">${esc(i.c||'?')}</span>::<button class="cr-f" title="Call details" onclick="calls_detail(this)">${esc(i.f||'?')}</button>${i.aliases?.length?' [ambiguous]':''}${inst}(<span class="cr-a">${esc(i.a)}</span>)${cb}</span><span class="call-actions">${i.address?native_button(i.address):''}<button class="btn" title="Generate LuaBNM script" onclick="calls_action(this,'copy')">LuaBNM</button><button class="btn" onclick="calls_action(this,'run')">Recall</button><button class="btn" title="Edited Recall" onclick="calls_action(this,'edit')">Edit</button><button class="btn ignore_method" title="Remove history and stop recording this method" onclick="calls_ignore_one(${i.m},true)">Ignore</button></span></div>`;
  }).join('');
    const markup='<div style="height:'+height*start+'px"></div>'+h+'<div style="height:'+height*(items.length-end)+'px"></div>';
    if(markup!==out.last_markup||!out.firstElementChild||out.firstElementChild.className==='empty-pane'){
      out.innerHTML=markup;
      out.last_markup=markup;
    }
    out.querySelectorAll('.calls-row').forEach((el,k)=>el.callData=items[start+k]);
  };
  out.onscroll=()=>{if(!out.scheduled)out.scheduled=requestAnimationFrame(()=>{out.scheduled=0;if(out.paint)out.paint();});};
  out.paint=paint;
  paint();
  if(follow.checked){out.scrollTop=out.scrollHeight;paint();}
}

function calls_pick_caller(c){
  document.getElementById('calls-filter').value=c;
  calls_render();
}

async function calls_show_callers(id){
  const request=++calls_callers_request;
  const box=document.getElementById('calls-callers');
  const d=await fetch('/api/calls/callers?m='+id,{cache:'no-store'}).then(r=>r.ok?r.json():null).catch(()=>null);
  if(request!==calls_callers_request)return;
  if(!d||!d.callers||!d.callers.length){box.style.display='none';return;}
  box.style.display='flex';
  box.innerHTML='<span style="color:var(--fg-mut)">Callers:</span>'+d.callers.map(c=>`<span data-c="${esc(c.c)}" onclick="calls_pick_caller(this.dataset.c)">${esc(c.c)}<b>${c.n}</b></span>`).join('')+`<span style="margin-left:auto" onclick="this.parentElement.style.display='none'">×</span>`;
}

async function calls_watch_class(ns,cls){
  let r=await fetch('/api/calls/watch',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({asm:'',ns,cls})}).then(r=>r.json()).catch(()=>({error:'request failed'}));
  if(r.error){notice(r.error);return;}
  switch_tab('calls');
}

const lua_keywords=new Set(['and','break','do','else','elseif','end','false','for','function','goto','if','in','local','nil','not','or','repeat','return','then','true','until','while']);
const lua_api_list=[
  ['find_class','(name [, assembly])','class'],['find_object','(class)','object'],['find_objects_of_type','(class)','list'],
  ['hook_method','(class, method, count|"sig", fn [, asm])','hook'],['unhook_method','(id)','hook'],['unhook_all_methods','()','hook'],
  ['hook_list','()','hook'],['hook_original','(...)','hook'],['hook_caller','()','hook'],['has_method_hook','(id)','hook'],['HOOK_NULL','','hook'],
  ['get_hook','(id)','hook'],['set_hook_callback','(id, fn)','hook'],
  ['find_classes','(text [, path, limit])','reflect'],['find_methods','(text [, path, limit])','reflect'],['find_fields','(text [, path, limit])','reflect'],
  ['find_properties','(text [, path, limit])','reflect'],['find_members','(text [, path, limit])','reflect'],['list_assemblies','()','reflect'],
  ['list_classes','([path, limit])','reflect'],['dump_class','(class)','reflect'],
  ['print','(...)','core'],['require','(module)','core'],['every','(seconds, fn)','task'],['after','(seconds, fn)','task'],['cancel','(id)','task'],['cancel_all','()','task'],
  ['on_update','(fn)','task'],['set_tick_hook','(fn)','task'],['has_tick_hook','()','task'],['on_game_start','(fn)','task'],['main_thread','(fn)','task'],
  ['get_time','()','core'],['type_name','(value)','core'],
  ['vec2','(x, y)','math'],['vec3','(x, y, z)','math'],['vec4','(x, y, z, w)','math'],['quat','(x, y, z, w)','math'],['color','(r, g, b [, a])','math'],
  ['destroy','(obj)','core'],['is_valid','(obj)','core'],['wrap','(addr, class)','core'],['get_builtin_resource','(type, name)','core'],
  ['http','','net'],['json','','net'],['fs','','files'],['memory','','core'],['bit','','core'],['base64','','core'],['pack','','core'],
  ['http.get_async','(url, fn)','net'],['http.post_async','(url, body, fn)','net'],['http.request_async','(options, fn)','net'],
  ['http.set_ssl_verify','(on)','net'],['http.set_ca_file','(path)','net'],
  ['audio','','audio'],['audio.load','(path_or_bytes)','audio'],['audio.play','(clip, options)','audio'],['audio.stop','(handle)','audio'],
  ['audio.decode','(path_or_bytes)','audio'],['audio.route_to_mic','(clip, loop)','audio'],['audio.restore_mic','()','audio'],
  ['dev','','core'],['dev.guard','(fn)','core'],['dev.self_test','()','core'],['dev.info','()','core'],['dev.main_tasks','(on)','core'],
  ['dev.debug_pcall','(on)','core'],['dev.guard_calls','(on)','core'],['dev.log_path','()','core'],['dev.log_clear','()','core'],
  ['has_class','(name [, assembly])','core'],
  ['enum_values','(class)','core'],['enum_name','(class, value)','core'],
  ['to_table','(array_or_list)','core'],['make_array','(class, table)','core'],['make_byte_array','(string)','core'],
  ['make_float_array','(table_or_string)','core'],['array_set','(arr, table [, offset])','core'],['array_set_floats','(arr, values [, offset])','core'],
  ['array_to_string','(arr)','core'],
  ['hex','(number)','core'],['memory.patch','(addr, bytes)','core'],['memory.restore','([addr|"all"])','core'],['memory.patches','()','core'],['memory.nop','(addr, length)','core'],['parse_hex','(string)','core'],['set_timescale','(value)','core'],['get_timescale','()','core'],
  ['log_info','(...)','core'],['log_warn','(...)','core'],['log_error','(...)','core'],['il2cpp_loaded','()','core'],
  ['scene','','core'],['xr','','core']
];
const lua_member_sugar=['list_methods','list_fields','list_properties','list_members','list_parents','list_interfaces','list_nested','class_info','dump','get_method','get_field','set_field','get_component','add_component','get_component_in_children','get_class','debug_info','new','is_valid'];
const lua_api_names=new Set(lua_api_list.map(a=>a[0]));

function lua_hl_esc(s){return s.replace(/&/g,'&amp;').replace(/</g,'&lt;').replace(/>/g,'&gt;');}

function lua_token_line(line,incoming,paint){
  const marks=/((?:--)?\[)(=*)\[|--|["']/g;
  const words=/0[xX](?:[0-9a-fA-F]+(?:\.(?!\.)[0-9a-fA-F]*)?|\.[0-9a-fA-F]+)(?:[pP][+-]?\d+)?|(?:\d+\.(?!\.)\d*|\.\d+|\d+)(?:[eE][+-]?\d+)?|[A-Za-z_][A-Za-z0-9_]*|[+\-*\/%^#&~|<>=.:,;(){}\[\]]+/g;
  const emit=(kind,text)=>kind&&text?'<span class="'+kind+'">'+lua_hl_esc(text)+'</span>':lua_hl_esc(text);
  let html='',pos=0,state=incoming;
  function plain(end){
    if(!paint){pos=end;return;}
    words.lastIndex=pos;
    let token;
    while((token=words.exec(line))&&token.index<end){
      const offset=token.index,text=token[0].slice(0,end-offset),first=text[0];
      let kind;
      if(lua_keywords.has(text))kind='c-kw';
      else if(/[A-Za-z_]/.test(first)){
        const previous=line[offset-1];
        if(lua_api_names.has(text)&&previous!=='.'&&previous!==':')kind='c-gl';
        else if(/^[ \t]*\(/.test(line.slice(offset+text.length)))kind='c-fn';
      }else if(/[0-9]/.test(first)||(first==='.'&&/[0-9]/.test(text[1]||'')))kind='c-nm';
      else kind='c-op';
      html+=emit('',line.slice(pos,offset))+emit(kind,text);
      pos=offset+text.length;
    }
    html+=emit('',line.slice(pos,end));pos=end;
  }
  while(pos<line.length||state){
    if(state){
      const start=pos;
      let end=line.length,next='';
      if(state[0]==='s'){
        const quote=state[1];
        let match_pos=pos;
        if(state[2]==='z')while(match_pos<line.length&&/\s/.test(line[match_pos]))match_pos++;
        if(match_pos===line.length&&state[2]==='z')next=state;
        for(let i=match_pos;i<line.length;i++){
          if(line[i]===quote){end=i+1;break;}
          if(line[i]!=='\\')continue;
          if(i+1===line.length){next='s'+quote;break;}
          if(line[++i]==='z'){
            while(i+1<line.length&&/\s/.test(line[i+1]))i++;
            if(i+1===line.length){next='s'+quote+'z';break;}
          }
        }
      }else{
        const close=']'+state.slice(1)+']',found=line.indexOf(close,pos);
        if(found<0)next=state;
        else end=found+close.length;
      }
      if(paint)html+=emit(state[0]==='c'?'c-cm':'c-st',line.slice(start,end));
      pos=end;state=next;
      if(pos===line.length)break;
      continue;
    }
    marks.lastIndex=pos;
    const mark=marks.exec(line);
    if(!mark){plain(line.length);break;}
    plain(mark.index);
    if(mark[0]==='--'){
      if(paint)html+=emit('c-cm',line.slice(pos));
      break;
    }
    const kind=mark[1]&&mark[1][0]==='-'?'c-cm':'c-st';
    if(paint)html+=emit(kind,mark[0]);
    state=mark[1]?(kind==='c-cm'?'c':'l')+mark[2]:'s'+mark[0];
    pos=marks.lastIndex;
    if(pos===line.length&&state[0]==='s')state='';
  }
  return {state,html};
}

function lua_viewport(editor,layer,gutter=null){
  const lines_node=document.createElement('div'),gutter_node=gutter&&document.createElement('div');
  lines_node.className='code_lines';
  layer.append(lines_node);
  if(gutter_node){gutter_node.className='code_lines';gutter.append(gutter_node);}
  let text=null,lines=[],states=[''],dirty=true,composing=false,frame=0,last_first=-1,last_last=-1,metrics_dirty=true,line_height,pad_top,pad_left;
  function render(){
    frame=0;
    const width=editor.clientWidth,height=editor.clientHeight;
    if(!width||!height)return;
    if(metrics_dirty){
      const style=getComputedStyle(editor);
      line_height=parseFloat(style.lineHeight)||18;
      pad_top=parseFloat(style.paddingTop)||0;
      pad_left=parseFloat(style.paddingLeft)||0;
      metrics_dirty=false;
    }
    if(dirty){
      const value=editor.value;
      dirty=false;
      if(value!==text){
        const updated=value.split('\n');
        let common=0;
        while(common<states.length-1&&common<updated.length&&updated[common]===lines[common])common++;
        states.length=common+1;
        lines=updated;text=value;last_first=-1;
      }
    }
    const top=editor.scrollTop,left=editor.scrollLeft,first=Math.min(lines.length-1,Math.max(0,Math.floor((top-pad_top)/line_height)-3));
    const last=Math.min(lines.length,Math.ceil((top+height-pad_top)/line_height)+3);
    layer.style.width=width+'px';
    layer.style.height=height+'px';
    lines_node.style.transform='translate('+String(pad_left-left)+'px,'+String(pad_top+first*line_height-top)+'px)';
    if(gutter_node)gutter_node.style.transform='translateY('+String(pad_top+first*line_height-top)+'px)';
    if(!composing&&(first!==last_first||last!==last_last)){
      while(states.length<=first)states.push(lua_token_line(lines[states.length-1],states[states.length-1],false).state);
      const html=[],numbers=[];
      let paint_budget=12000;
      for(let i=first;i<last;i++){
        const line=lines[i],paint=line.length<=2048&&line.length<=paint_budget,token=lua_token_line(line,states[i],paint);
        if(paint)paint_budget-=line.length;
        if(states.length===i+1)states.push(token.state);
        html.push('<div class="code_line" style="height:'+line_height+'px">'+(paint?token.html:lua_hl_esc(line))+'</div>');
        if(gutter_node)numbers.push('<div class="code_line" style="height:'+line_height+'px">'+(i+1)+'</div>');
      }
      lines_node.innerHTML=html.join('');
      if(gutter_node)gutter_node.innerHTML=numbers.join('');
      last_first=first;last_last=last;
    }
    layer.style.visibility=composing?'hidden':'';
    editor.classList.toggle('code_painted',!composing);
  }
  function queue(){
    if(!frame)frame=requestAnimationFrame(render);
  }
  editor.addEventListener('scroll',queue,{passive:true});
  editor.addEventListener('compositionstart',()=>{
    composing=true;layer.style.visibility='hidden';editor.classList.remove('code_painted');
  });
  editor.addEventListener('compositionend',()=>{composing=false;dirty=true;queue();});
  if(typeof ResizeObserver==='function')new ResizeObserver(()=>{metrics_dirty=true;queue();}).observe(editor);
  else window.addEventListener('resize',()=>{metrics_dirty=true;queue();});
  queue();
  return {
    update(){dirty=true;queue();},
    metrics(){metrics_dirty=true;last_first=-1;queue();}
  };
}

const ws_viewport=lua_viewport(document.getElementById('lua-editor'),document.getElementById('lua-hl'),document.getElementById('ws-gutter'));
function lua_hl_sync(){ws_viewport.update();}

const ac={items:[],sel:0,open:false,start:0,class_cache:{},char_w:7.2};

function ac_measure(){
  let cv=document.createElement('canvas');
  let c=cv.getContext&&cv.getContext('2d');
  if(!c)return;
  const style=getComputedStyle(document.getElementById('lua-editor'));
  c.font=style.fontSize+' '+style.fontFamily;
  ac.char_w=c.measureText('M').width||7.2;
}

function ac_find_full(name){
  if(!all_cls_cache)return null;
  let want=name.toLowerCase();
  return all_cls_cache.find(c=>((c.ns?c.ns+'.':'')+c.name).toLowerCase()===want)||all_cls_cache.find(c=>c.name.toLowerCase()===want)||null;
}

async function ac_class_members(full){
  if(ac.class_cache[full])return ac.class_cache[full];
  let c=ac_find_full(full);
  if(!c){
    all_cls_cache=await class_page_search({q:full},100).catch(()=>[]);
    c=ac_find_full(full);
  }
  if(!c)return [];
  let d=await fetch(`/api/class?a=${encodeURIComponent(c.a)}&ns=${encodeURIComponent(c.ns||'')}&n=${encodeURIComponent(c.name)}`).then(r=>r.json()).catch(()=>null);
  let items=[];
  if(d){
    for(let f of d.fields||[])items.push({t:f.name,k:'fld',d:insp_short(f.type)});
    for(let p of d.props||[])items.push({t:p.name,k:'prop',d:insp_short(p.type)});
    for(let m of d.methods||[])items.push({t:m.name,k:'fn',d:'('+(m.params||[]).map(p=>insp_short(p.t)+' '+p.n).join(', ')+') '+insp_short(m.ret)});
  }
  ac.class_cache[full]=items;
  return items;
}

/*infer:begin*/
const infer_vector_members = {
    'UnityEngine.Vector2': [['x', 'field', 'number'], ['y', 'field', 'number'], ['length', 'method', 'number'], ['normalized', 'method', 'UnityEngine.Vector2'], ['dot', 'method', 'number'], ['distance', 'method', 'number']],
    'UnityEngine.Vector3': [['x', 'field', 'number'], ['y', 'field', 'number'], ['z', 'field', 'number'], ['length', 'method', 'number'], ['normalized', 'method', 'UnityEngine.Vector3'], ['dot', 'method', 'number'], ['distance', 'method', 'number']],
    'UnityEngine.Vector4': [['x', 'field', 'number'], ['y', 'field', 'number'], ['z', 'field', 'number'], ['w', 'field', 'number'], ['length', 'method', 'number'], ['normalized', 'method', 'UnityEngine.Vector4'], ['dot', 'method', 'number'], ['distance', 'method', 'number']],
    'UnityEngine.Quaternion': [['x', 'field', 'number'], ['y', 'field', 'number'], ['z', 'field', 'number'], ['w', 'field', 'number']],
    'UnityEngine.Color': [['r', 'field', 'number'], ['g', 'field', 'number'], ['b', 'field', 'number'], ['a', 'field', 'number']]
};

const infer_component_calls = new Set(['get_component', 'add_component', 'get_component_in_children', 'GetComponent', 'AddComponent', 'GetComponentInChildren', 'GetComponentInParent']);
const infer_sugar = ['get_component', 'add_component', 'get_component_in_children', 'get_field', 'set_field', 'get_method', 'get_generic_method', 'get_class', 'is_valid', 'list_methods', 'list_fields', 'list_properties', 'list_members', 'dump', 'debug_info'];

function infer_string_arg(text) {
    const m = /^\s*(?:"([^"]*)"|'([^']*)')/.exec(text);
    return m ? (m[1] !== undefined ? m[1] : m[2]) : null;
}

function infer_split_chain(text) {
    const head = /^\s*([A-Za-z_][A-Za-z0-9_]*)/.exec(text);
    if (!head) return null;
    const parts = [];
    let at = head[0].length;
    while (at < text.length) {
        const rest = text.slice(at);
        let m;
        if ((m = /^\s*\(((?:[^()"']|"[^"]*"|'[^']*')*)\)/.exec(rest))) parts.push({ call: m[1] });
        else if ((m = /^\s*\[((?:[^\]"']|"[^"]*"|'[^']*')*)\]/.exec(rest))) parts.push({ index: m[1] });
        else if ((m = /^\s*\.\s*([A-Za-z_][A-Za-z0-9_]*)/.exec(rest))) parts.push({ dot: m[1] });
        else if ((m = /^\s*:\s*([A-Za-z_][A-Za-z0-9_]*)/.exec(rest))) parts.push({ colon: m[1] });
        else break;
        at += m[0].length;
    }
    return at >= text.trim().length ? { head: head[1], parts } : null;
}

function infer_element(type) {
    return type && type.array ? { name: type.name } : null;
}

async function infer_member_type(type, name, call_args, members_of) {
    if (infer_vector_members[type.name]) {
        const hit = infer_vector_members[type.name].find(row => row[0] === name);
        return hit && hit[2].includes('.') ? { name: hit[2] } : null;
    }
    if (infer_component_calls.has(name)) {
        const wanted = infer_string_arg(call_args || '');
        return wanted ? { name: wanted } : null;
    }
    if (name === 'get_class') return { ...type, class_ref: true };
    const rows = await members_of(type.name, type.assembly);
    const hit = rows.find(row => row.name === name && (row.kind !== 'method' || call_args !== undefined)) || rows.find(row => row.name === name);
    if (!hit || !hit.type || hit.type === '?') return null;
    const array = /\[\]$/.test(hit.type);
    return { name: array ? hit.type.slice(0, -2) : hit.type, array };
}

async function infer_chain(text, source, members_of, depth) {
    if (depth > 8) return null;
    const chain = infer_split_chain(text);
    if (!chain) return null;
    let type = null;
    let parts = chain.parts;
    const head = chain.head;
    if (head === 'find_class' && parts[0] && parts[0].call !== undefined) {
        const name = infer_string_arg(parts[0].call);
        if (!name) return null;
        const second = /^\s*(?:"[^"]*"|'[^']*')\s*,\s*["']([^"']+)["']/.exec(parts[0].call);
        type = { name, class_ref: true };
        if (second) type.assembly = second[1];
        parts = parts.slice(1);
    } else if (((head === 'asset_bundle' && parts[0]?.dot === 'load_from_file') || (head === 'AssetBundle' && parts[0]?.dot === 'LoadFromFile')) && parts[1]?.call !== undefined) {
        type = { name: 'UnityEngine.AssetBundle' };
        parts = parts.slice(2);
    } else if (head === 'find_object' && parts[0] && parts[0].call !== undefined) {
        type = { name: 'UnityEngine.GameObject' };
        parts = parts.slice(1);
    } else if (head === 'find_objects_of_type' && parts[0] && parts[0].call !== undefined) {
        const name = infer_string_arg(parts[0].call);
        if (!name) return null;
        type = { name, array: true };
        parts = parts.slice(1);
    } else if (/^(vec2|vec3|vec4|quat|color)$/.test(head) && parts[0] && parts[0].call !== undefined) {
        type = { name: { vec2: 'UnityEngine.Vector2', vec3: 'UnityEngine.Vector3', vec4: 'UnityEngine.Vector4', quat: 'UnityEngine.Quaternion', color: 'UnityEngine.Color' }[head] };
        parts = parts.slice(1);
    } else if (head === 'scene') {
        const first = parts[0];
        if (first && first.dot === 'find_objects_of_type' && parts[1] && parts[1].call !== undefined) {
            const name = infer_string_arg(parts[1].call);
            if (!name) return null;
            type = { name, array: true };
            parts = parts.slice(2);
        } else if (first && first.dot === 'get_objects') {
            type = { name: 'UnityEngine.GameObject', array: true };
            parts = parts.slice(first && parts[1] && parts[1].call !== undefined ? 2 : 1);
        } else if (first && (first.dot === 'find_object' || first.index !== undefined || first.dot)) {
            type = { name: 'UnityEngine.GameObject' };
            parts = parts.slice(first.dot === 'find_object' && parts[1] && parts[1].call !== undefined ? 2 : 1);
        } else return null;
    } else {
        type = await infer_variable(head, source, members_of, depth + 1);
        if (!type) return null;
    }
    for (let i = 0; i < parts.length && type; ++i) {
        const part = parts[i];
        if (part.index !== undefined) {
            type = infer_element(type);
        } else if (part.call !== undefined) {
            continue;
        } else {
            const name = part.dot || part.colon;
            const next = parts[i + 1];
            const args = next && next.call !== undefined ? next.call : (part.colon ? '' : undefined);
            if (type.array) return null;
            type = await infer_member_type(type, name, args, members_of);
        }
    }
    return type;
}

async function infer_variable(name, source, members_of, depth) {
    const self_hook = new RegExp('hook_method\\(\\s*["\']([^"\']+)["\']\\s*,[^\\n]*?function\\s*\\(\\s*' + name + '\\b').exec(source);
    if (self_hook) return { name: self_hook[1] };
    const loop = new RegExp('for\\s+[A-Za-z_][\\w]*\\s*,\\s*' + name + '\\s+in\\s+ipairs\\s*\\((.*)\\)\\s*do').exec(source);
    if (loop) {
        const list = await infer_chain(loop[1], source, members_of, depth + 1);
        if (list && list.array) return { name: list.name };
    }
    const pattern = new RegExp('(?:^|\\n)[ \\t]*(?:local\\s+)?' + name + '\\s*=\\s*([^\\n]+)', 'g');
    let last = null;
    let m;
    while ((m = pattern.exec(source))) last = m[1].replace(/\s*--.*$/, '').replace(/;\s*$/, '');
    return last ? infer_chain(last, source, members_of, depth + 1) : null;
}

async function infer_members(source_before, members_of) {
    const line = source_before.slice(source_before.lastIndexOf('\n') + 1);
    const m = /((?:[A-Za-z_][A-Za-z0-9_]*)(?:\s*(?:\((?:[^()"']|"[^"]*"|'[^']*')*\)|\[(?:[^\]"']|"[^"]*"|'[^']*')*\]|\.\s*[A-Za-z_][A-Za-z0-9_]*|:\s*[A-Za-z_][A-Za-z0-9_]*))*)\s*([.:])\s*([A-Za-z0-9_]*)$/.exec(line);
    if (!m) return null;
    const type = await infer_chain(m[1], source_before.slice(0, source_before.length - line.length), members_of, 0);
    if (!type || type.array) return null;
    let rows;
    if (infer_vector_members[type.name]) rows = infer_vector_members[type.name].map(row => ({ name: row[0], kind: row[1], type: row[2], static: false, params: '' }));
    else rows = await members_of(type.name, type.assembly);
    const typed = m[3].toLowerCase();
    const wanted = rows.filter(row => row.name.toLowerCase().startsWith(typed) || (typed.length > 1 && row.name.toLowerCase().includes(typed)));
    const colon = m[2] === ':';
    let pick = wanted.filter(row => colon ? row.kind === 'method' : row.kind !== 'method' || type.class_ref);
    if (!pick.length) pick = wanted;
    const items = pick.map(row => ({ name: row.name, kind: row.kind, type: row.type, params: row.params, static: row.static }));
    if (colon && !infer_vector_members[type.name]) for (const name of infer_sugar) if (name.startsWith(typed)) items.push({ name, kind: 'sugar', type: '', params: '', static: false });
    return { start: m[3].length, type: type.name, items };
}
/*infer:end*/
async function ac_members_of(name,assembly=''){
  const rows=await fetch('/api/bridge/members?'+new URLSearchParams({class:name,a:assembly})).then(r=>r.json()).catch(()=>({items:[]}));
  return rows.items||[];
}
function ac_vars(text){
  let vars={},re=/(?:local\s+)?([A-Za-z_][A-Za-z0-9_]*)\s*=\s*find_class\(\s*["']([^"']+)["']/g,m;
  while((m=re.exec(text)))vars[m[1]]=m[2];
  return vars;
}

async function ac_collect(text,pos){
  let before=text.slice(0,pos);
  let line=before.slice(before.lastIndexOf('\n')+1);
  let m;
  if((m=/\b(?:find_class|has_class|find_object|find_objects_of_type|dump_class|enum_values|enum_name|make_array|new_struct)\(\s*["']([^"']*)$/.exec(line))){
    all_cls_cache=await class_page_search({q:m[1]},60).catch(()=>[]);
    let q=m[1].toLowerCase(),out=[];
    for(let c of all_cls_cache){
      let full=(c.ns?c.ns+'.':'')+c.name;
      if(full.toLowerCase().includes(q)){out.push({t:full,k:'cls',d:c.a});if(out.length>=60)break;}
    }
    return {start:pos-m[1].length,items:out};
  }
  if((m=/\b(?:find_class|has_class)\(\s*["'][^"']*["']\s*,\s*["']([^"']*)$/.exec(line))){
    const q=m[1].toLowerCase(),rows=await fetch('/api/assemblies').then(r=>r.json()).catch(()=>[]);
    return {start:pos-m[1].length,items:rows.filter(a=>a.toLowerCase().includes(q)).slice(0,60).map(a=>({t:a,k:'asm',d:'assembly'}))};
  }
  if((m=/\b(?:assembly|list_classes)\(\s*["']([^"']*)$/.exec(line))){
    const q=m[1].toLowerCase(),rows=await fetch('/api/assemblies').then(r=>r.json()).catch(()=>[]);
    return {start:pos-m[1].length,items:rows.filter(a=>a.toLowerCase().includes(q)).slice(0,60).map(a=>({t:a,k:'asm',d:'assembly'}))};
  }
  if((m=/\bhook_method\(\s*["']([^"']*)$/.exec(line))){
    all_cls_cache=await class_page_search({q:m[1]},60).catch(()=>[]);
    const q=m[1].toLowerCase(),out=[];
    for(const c of all_cls_cache){const full=(c.ns?c.ns+'.':'')+c.name;if(full.toLowerCase().includes(q)){out.push({t:full,k:'cls',d:c.a});if(out.length>=60)break;}}
    return {start:pos-m[1].length,items:out};
  }
  if((m=/(?:["']([\w.]+)["']\s*\)\s*[:.]\s*(?:get_method|get_field|set_field|get_generic_method)\(\s*["']([^"']*)$)/.exec(line))){
    const q=m[2].toLowerCase(),want=/get_method|get_generic/.test(line)?'fn':'fld';
    const items=(await ac_class_members(m[1])).filter(i=>(want==='fn'?i.k==='fn':i.k!=='fn')&&i.t.toLowerCase().includes(q));
    return {start:pos-m[2].length,items:items.slice(0,60)};
  }
  if((m=/hook_method\(\s*["']([^"']+)["']\s*,\s*["']([^"']*)$/.exec(line))){
    let items=(await ac_class_members(m[1])).filter(i=>i.k==='fn'&&i.t.toLowerCase().includes(m[2].toLowerCase()));
    return {start:pos-m[2].length,items:items.slice(0,60)};
  }
  {
    const found=await infer_members(before,ac_members_of).catch(()=>null);
    if(found&&found.items.length)return {start:pos-found.start,items:found.items.slice(0,80).map(i=>({t:i.name,k:i.kind==='method'||i.kind==='sugar'?'fn':i.kind==='property'?'prop':'fld',d:(i.kind==='method'&&i.params!==undefined?'('+i.params+') ':'')+(i.type?': '+i.type:'')}))};
  }
  if((m=/([A-Za-z_][A-Za-z0-9_]*)\s*[.:]([A-Za-z0-9_]*)$/.exec(line))){
    let vars=ac_vars(text),q=m[2].toLowerCase(),items=[];
    if(vars[m[1]]){
      items=(await ac_class_members(vars[m[1]])).filter(i=>i.t.toLowerCase().startsWith(q)||(q.length>1&&i.t.toLowerCase().includes(q)));
    }
    for(let s of lua_member_sugar)if(s.startsWith(q)&&vars[m[1]])items.push({t:s,k:'api',d:'LuaBNM'});
    return {start:pos-m[2].length,items:items.slice(0,60)};
  }
  if((m=/([A-Za-z_][A-Za-z0-9_]*)$/.exec(line))){
    let q=m[1].toLowerCase(),items=[],seen=new Set();
    if(q.length<1)return null;
    for(let [n,sig,k] of lua_api_list)if(n.toLowerCase().startsWith(q)){items.push({t:n,k:'api',d:sig});seen.add(n);}
    for(let k of lua_keywords)if(k.startsWith(q)&&k!==q){items.push({t:k,k:'kw',d:''});seen.add(k);}
    let words=text.match(/[A-Za-z_][A-Za-z0-9_]{2,}/g)||[];
    for(let w of words)if(!seen.has(w)&&w!==m[1]&&w.toLowerCase().startsWith(q)){seen.add(w);items.push({t:w,k:'var',d:''});if(items.length>40)break;}
    return {start:pos-m[1].length,items};
  }
  return null;
}

function ac_caret_xy(ed){
  let before=ed.value.slice(0,ed.selectionStart);
  let lines=before.split('\n');
  let row=lines.length-1,col=lines[row].length;
  return {x:10+col*ac.char_w-ed.scrollLeft,y:10+(row+1)*21-ed.scrollTop};
}

function ac_render(){
  let pop=document.getElementById('lua-ac'),ed=document.getElementById('lua-editor');
  if(!ac.items.length){pop.classList.remove('open');ac.open=false;return;}
  let xy=ac_caret_xy(ed);
  pop.style.left=Math.max(0,Math.min(xy.x,ed.clientWidth-220))+'px';
  pop.style.top=Math.min(xy.y,Math.max(0,ed.clientHeight-200))+'px';
  pop.innerHTML=ac.items.map((it,i)=>`<div class="ac-item${i===ac.sel?' sel':''}" data-i="${i}"><span class="k">${it.k}</span><span>${lua_hl_esc(it.t)}</span><span class="d">${lua_hl_esc(it.d||'')}</span></div>`).join('')+'<div class="ac-foot">Up/Down select, Enter or Tab accept, Esc close</div>';
  pop.classList.add('open');ac.open=true;
  let s=pop.querySelector('.ac-item.sel');if(s)s.scrollIntoView({block:'nearest'});
}

function ac_close(){ac.items=[];document.getElementById('lua-ac').classList.remove('open');ac.open=false;}

let ac_seq=0;
async function ac_update(force){
  let ed=document.getElementById('lua-editor'),my=++ac_seq;
  if(ws.large||ed.selectionStart!==ed.selectionEnd){ac_close();return;}
  let r=await ac_collect(ed.value,ed.selectionStart).catch(()=>null);
  if(my!==ac_seq)return;
  if(!r||!r.items.length||(!force&&r.items.length===1&&r.items[0].t===ed.value.slice(r.start,ed.selectionStart))){ac_close();return;}
  ac.start=r.start;ac.items=r.items;ac.sel=0;ac_render();
}

function ac_accept(i){
  let it=ac.items[i],ed=document.getElementById('lua-editor');
  if(!it)return;
  let pos=ed.selectionStart;
  lua_editor_insert(ed,it.t,ac.start,pos);
  ++ac_seq;
  ac_close();
}

(function(){
  const ed=document.getElementById('lua-editor');
  ac_measure();
  ed.addEventListener('input',e=>{lua_hl_sync();if(!e.isComposing)ac_update(false);else{++ac_seq;ac_close();}});
  ed.addEventListener('scroll',()=>{
    if(ac.open)ac_render();
  });
  ed.addEventListener('blur',()=>setTimeout(ac_close,150));
  ed.addEventListener('keydown',e=>{
    if(e.isComposing||e.keyCode===229)return;
    if(ac.open){
      if(e.key==='ArrowDown'||e.key==='ArrowUp'){
        e.preventDefault();e.stopImmediatePropagation();
        ac.sel=(ac.sel+(e.key==='ArrowDown'?1:ac.items.length-1))%ac.items.length;ac_render();return;
      }
      if(e.key==='Enter'||e.key==='Tab'){
        e.preventDefault();e.stopImmediatePropagation();ac_accept(ac.sel);return;
      }
      if(e.key==='Escape'){e.preventDefault();e.stopImmediatePropagation();ac_close();return;}
    }
    if(e.ctrlKey&&e.code==='Space'){e.preventDefault();e.stopImmediatePropagation();ac_update(true);}
  },true);
  document.getElementById('lua-ac').addEventListener('mousedown',e=>{
    let el=e.target.closest('.ac-item');
    if(el){e.preventDefault();ac_accept(parseInt(el.dataset.i));}
  });
})();

setup_controls();
const lua_examples={
  'Hello world':'print("hello from LuaBNM")\n',
  'Find a class':'local cls = find_class("UnityEngine.Camera")\nprint(cls:is_valid())\nfor _, hit in ipairs(find_classes("Player", nil, 20)) do\n  print(hit.name)\nend\n',
  'Hook a method':'hook_method("Namespace.Player", "TakeDamage", 1, function(self, amount)\n  print("damage", amount)\n  return hook_original(self, amount)\nend)\n',
  'Run every frame':'on_update(function(dt)\n  -- runs on the Unity main thread\nend)\n',
  'Patch bytes':'local address = "0x7D00000000"\nlocal original = memory.patch(address, "1F 20 03 D5")\nprint(#original, #memory.patches())\nmemory.restore(address)\n',
  'Live objects':'for _, obj in ipairs(find_objects_of_type("UnityEngine.Camera")) do\n  print(obj.name)\nend\n'
};
(function(){
  const select=document.getElementById('lua-examples');
  for(const name of Object.keys(lua_examples))select.add(new Option(name,name));
  const ed=document.getElementById('lua-editor'),pos=document.getElementById('ws-pos');
  const report=()=>{
    const before=ed.value.slice(0,ed.selectionStart),line=before.split('\n');
    pos.textContent='Ln '+line.length+', Col '+(line[line.length-1].length+1);
  };
  for(const name of ['keyup','click','input','focus'])ed.addEventListener(name,report);
  ed.addEventListener('keydown',e=>{
    if((e.ctrlKey||e.metaKey)&&e.key==='Enter'){e.preventDefault();ws_run();}
  });
})();
function lua_example(name){
  const code=lua_examples[name];
  const ed=document.getElementById('lua-editor');
  if(!code||!ws.active)return ws_log('Open a file first, then pick an example.');
  lua_editor_insert(ed,code,ed.selectionStart,ed.selectionEnd);
}
const ue=id=>document.getElementById('ue_'+id);
const ue_tabs=new Map();
let ue_active=null,ue_scope='Instance',ue_items=[],ue_target=null,ue_hits=[],ue_request=0;
function ue_log(message){
  const log=ue('log'),batch=document.createDocumentFragment();
  for(const line of String(message).slice(-65536).split('\n').slice(-500)){
    const node=document.createElement('div');node.textContent=line;batch.append(node);
  }
  log.append(batch);
  while(log.childElementCount>2000)log.firstChild.remove();
  log.scrollTop=log.scrollHeight;
}
async function ue_api(path,data,signal){
  const options=data?{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(data)}:{};
  if(signal)options.signal=signal;
  const res=await fetch('/api/'+path,options);
  const result=await res.json();
  if(!res.ok||result.error||result.ok===false)throw Error(result.error||res.status);
  return result;
}
function ue_setup(){
  setup_view_menu();
  for(const tab of document.querySelectorAll('.native_tabs [data-view]'))native_el('views').add(new Option(tab.textContent,tab.dataset.view));
  for(const b of ue('scope').querySelectorAll('button'))b.onclick=()=>{
    ue_scope=b.textContent;
    for(const x of ue('scope').querySelectorAll('button'))x.classList.toggle('scope_on',x===b);
    ue_render();
  };
  ue('scope').onchange=ue_render;
}
function ue_focus(id){
  const grid=document.querySelector('#pnl-scene .scene-mgr');
  if(id!=='ue_chips'&&grid.classList.contains('expanded'))grid.querySelector('.ue_expand').click();
  document.getElementById(id).closest('.ue').scrollIntoView({block:'nearest',inline:'nearest'});
}
function ue_close(key){
  if(key)ue_tabs.delete(key);else ue_tabs.clear();
  if(!key||ue_active?.key===key){
    const last=Array.from(ue_tabs.values()).pop();
    if(last)return ue_open(last);
    ue_active=null;
    selected_go_addr=null;
    scene_reference=null;
    render_scene_reference();
    scene_inspect_generation++;
    scene_inspect_pending=0;
    document.getElementById('scene-insp').textContent='';
    ue('info').hidden=ue('members').hidden=true;
  }
  ue_chips();
}
function ue_chips(){
  const tabs=Array.from(ue_tabs.values());
  ue('chips').innerHTML=tabs.map(t=>`<button class="${t===ue_active?'selected':''}"><span>X</span>${esc(t.label)}</button>`).join('');
  Array.from(ue('chips').children).forEach((el,i)=>el.onclick=e=>e.target.tagName==='SPAN'?ue_close(tabs[i].key):ue_open(tabs[i]));
}
function ue_select(t){
  ue_tabs.set(t.key,t);
  ue_active=t;
  selected_go_addr=t.go?String(t.go).toLowerCase():null;
  render_scene_reference();
  ue_chips();
  ue('info').hidden=ue('members').hidden=!t.component;
  document.getElementById('scene-insp').hidden=!!t.component;
  if(!t.busy)ue_focus('ue_chips');
}
function ue_game(d){
  ue_select({key:'g'+d.addr,label:'[G] '+d.name,go:d.addr});
  const headers=document.querySelectorAll('#scene-insp .script-hdr,#scene-insp .builtin-hdr');
  (d.scripts||[]).forEach((sc,i)=>{
    const button=document.createElement('button');
    button.innerHTML=inspector_icon('ctrl')+'Inspect';
    button.onclick=e=>{e.stopPropagation();ue_open({key:'r'+sc.addr,label:'[R] '+sc.name+' "'+d.name+'"',go:d.addr,name:d.name,component:sc})};
    headers[i]?.append(button);
  });
}
async function ue_copy_reference(as_lua){
  const raw=ue_active?.component?.addr||ue_active?.go;
  if(!raw)return;
  const addr='0x'+String(raw).replace(/^0x/i,'');
  const value=as_lua?'wrap('+JSON.stringify(addr)+')':addr;
  try{await navigator.clipboard.writeText(value);}catch{manual_copy('Copy '+(as_lua?'Lua reference':'address'),value);}
}
function ue_type(type){
  const parts=String(type||'').split('.'),name=parts.pop();
  return `<span class="tree_text">${esc(parts.join('.'))}${parts.length?'.':''}</span><span class="prop">${esc(name)}</span>`;
}
async function ue_open(t){
  if(!t.component)return inspect_go(t.go);
  ++scene_inspect_generation;
  scene_inspect_pending=0;
  ue_select(t);
  const c=t.component;
  ue('type').innerHTML='<div>'+inspector_icon('component')+ue_type((c.ns?c.ns+'.':'')+c.name)+'</div>';
  ue('name').value=t.name;
  ue('go').disabled=!t.go;
  ue('asm').textContent=c.asm||c.a||'';
  ue('id').textContent=c.instance_id??'';
  if(!t.busy){ue_items=[];ue_render()}
  const initial_items=ue_items;
  try{
    const meta=await ue_api('class?'+new URLSearchParams({a:c.asm||c.a||'',ns:c.ns||'',n:c.name}));
    if(ue_active!==t||ue_items!==initial_items||ue_items.some(r=>r.running||r.editing))return;
    const known=new Map((c.fields||[]).map(f=>[(f.isProp?'prop':'field')+':'+f.name,f]));
    const items=[];
    for(const [kind,rows] of [['prop',meta.props],['field',meta.fields],['method',meta.methods]]){
      for(const row of rows||[]){
        const key=kind+':'+row.name;
        const value=kind==='method'||row.static?null:known.get(key);
        if(value)known.delete(key);
        items.push({...row,...value,kind,static:row.static??(kind!=='prop'&&row.s),type:row.type||row.ret});
      }
    }
    for(const row of known.values())items.unshift({...row,kind:row.isProp?'prop':'field'});
    ue_items=items;
    ue_render();
    if(!c.instance_id&&c.ns==='UnityEngine'){
      const id=await ue_invoke(c,'GetInstanceID',false,[]);
      if(ue_active===t)ue('id').textContent=id.value;
    }
  }catch(e){ue_log(e)}
}
function ue_render(){
  const q=ue('filter').value.toLowerCase();
  ue('members').innerHTML=ue_items.map((r,i)=>{
    if(!ue('scope').querySelector('.'+r.kind+' input').checked||!r.name.toLowerCase().includes(q)||ue_scope!=='All'&&!!r.static!==(ue_scope==='Static'))return '';
    const name=(r.declaring||r.decl||ue_active.component.name)+'.'+r.name;
    const type=String(r.type||'').split('.').pop();
    const is_bool=type==='Boolean';
    const reference=r.reference||r.addr||String(r.val).includes(' @ 0x')||parse_obj_ref(r.val);
    const full_type=String(r.type||'').includes('.')?ue_type(r.type):'<span class="value">'+esc(type)+'</span>';
    const label=is_bool?'<span class="tree_text">'+(String(r.val)==='true'?'True':'False')+'</span>':reference?'('+ue_type(r.type)+')':'<span class="value">'+esc(type)+'</span>';
    let body;
    if(r.kind==='field'&&r.val==null){
      body=`<button onclick="ue_read_field(${i})">Read field</button><i>${esc(r.read_state||'No value yet')} (${full_type})</i>`;
    }else if(r.kind==='method'||r.val==null){
      const params=r.params||[];
      const link=r.kind==='method'&&r.addr?native_button(r.addr).replace('Open in Native','Native'):'';
      body=`<button class="tint" onclick="ue_evaluate(${i})" aria-expanded="${!!r.editing}" ${r.running?'disabled':''}>${r.running?'Running…':params.length?'Evaluate ('+params.length+')':'Evaluate'}</button>${link}`;
    }else if(reference){
      body=`<button class="dark" onclick="ue_inspect(${i})">Inspect</button><div>${r.display?esc(r.display)+' ':''}${label}</div>`;
    }else{
      const writable=r.canWrite??(r.kind==='prop'?r.s:false);
      const input=is_bool?`type="checkbox" ${String(r.val)==='true'?'checked':''}`:`value="${esc(r.val)}"`;
      body=`${is_bool?'':label}<input ${input} ${writable?'':'disabled'}>${is_bool?label:''}${writable?'<button class="tint" onclick="ue_apply('+i+',this.parentElement.querySelector(&quot;input&quot;))">Apply</button>':''}`;
    }
    const params=r.params||[];
    const signature=r.kind==='method'?'('+params.map(p=>String(p.t).split('.').pop()).join(', ')+')':'';
    const editor=r.editing?`<form class="ue_args" onsubmit="event.preventDefault();ue_run(${i})">
      ${params.map((p,j)=>{
        const value=esc(r.draft[j]),key=String(p.t).split('.').pop(),numeric=/^(U?Int\d+|Byte|SByte|Double|Single|Decimal)$/.test(key);
        const control=key==='Boolean'?`<select onchange="ue_items[${i}].draft[${j}]=this.value"><option>false</option><option ${value==='true'?'selected':''}>true</option></select>`:`<input autocomplete="off" ${numeric?'inputmode="decimal" required':''} value="${value}" oninput="ue_items[${i}].draft[${j}]=this.value">`;
        return `<label><span>${esc(p.n||'arg'+j)} <small>${esc(p.t)}</small></span>${control}</label>`;
      }).join('')}
      <fieldset ${r.running?'disabled':''}><button class="tint" type="submit">Run</button><button type="button" onclick="ue_edit(${i},false)">Cancel</button></fieldset>
    </form>`:'';
    const output=r.output===undefined?'':`<output class="ue_result" role="status" data-error="${!!r.failed}">${esc(r.output)}</output>`;
    return `<div class="ue_member" data-member="${i}"><span class="${r.kind}" title="${esc(name+signature)}">${inspector_icon(r.kind)}<span class="member_name">${esc(r.name)}${esc(signature)}${r.kind==='method'?'<small>'+full_type+'</small>':''}</span></span><div class="${r.kind==='method'||r.val==null?'ue_eval':''}">${body}</div>${editor}${output}</div>`;
  }).join('')||'<div class="empty-pane">No matching members. Check the filter and scope.</div>';
}
function ue_invoke(c,method,is_static,args){
  return ue_api('invoke',{asm:c.asm||c.a,ns:c.ns,cls:c.name,method,static:!!is_static,instance:c.addr,args});
}
async function ue_read_field(i){
  const row=ue_items[i],tab=ue_active,c=tab?.component;
  if(!c||row?.kind!=='field')return;
  const path=row.static?'class?'+new URLSearchParams({a:c.asm||c.a||'',ns:c.ns||'',n:c.name,values:1}):'object/info?'+new URLSearchParams({addr:c.addr,fields:1});
  try{
    const snapshot=await ue_api(path);
    if(ue_active!==tab||ue_items[i]!==row)return;
    const field=snapshot.fields?.find(f=>f.name===row.name&&!!f.static===!!row.static);
    row.val=field?.val;
    row.read_state=field?'Null or unreadable':snapshot.truncated?'Snapshot limit reached':'Field unavailable';
  }catch(error){row.read_state='Read failed';ue_log(error)}
  if(ue_active===tab&&ue_items[i]===row)ue_render();
}
function ue_edit(i,open){
  const row=ue_items[i];
  if(!row||row.running)return;
  row.editing=open;
  row.draft??=(row.params||[]).map(p=>String(p.t).split('.').pop()==='Boolean'?'false':'');
  if(!open){delete row.draft;delete row.output}
  ue_render();
  const member=ue('members').querySelector('[data-member="'+i+'"]');
  member?.querySelector(open?'.ue_args input,.ue_args select':'.ue_eval button')?.focus({preventScroll:true});
  member?.scrollIntoView({block:'nearest'});
}
async function ue_evaluate(i){
  const row=ue_items[i];
  if(!['prop','method'].includes(row?.kind)||row.running)return;
  if(row.params?.length)return ue_edit(i,!row.editing);
  return ue_run(i);
}
async function ue_run(i){
  const r=ue_items[i],tab=ue_active;
  if(!tab||!r||r.running)return;
  const args=(r.params||[]).map((p,j)=>({t:p.t,v:r.draft[j]}));
  r.running=true;
  r.failed=false;
  delete r.output;
  ue_render();
  try{
    const result=await ue_invoke(tab.component,(r.kind==='prop'?'get_':'')+r.name,r.static,args);
    if(r.kind==='method'){
      r.output=r.type==='System.Void'?'Completed':String(result.value??'null');
      ue_log(r.name+' # '+r.output);
    }else{
      r.val=result.value;
      if(r.val==null)r.output='null';
    }
    r.editing=false;
  }catch(error){r.failed=true;r.output=error.message||String(error)}
  finally{
    r.running=false;
    if(ue_active===tab&&ue_items[i]===r){
      ue_render();
      const member=ue('members').querySelector('[data-member="'+i+'"]');
      member?.querySelector(r.failed?'.ue_args input,.ue_args select':'.ue_eval button')?.focus({preventScroll:true});
      member?.scrollIntoView({block:'nearest'});
    }
  }
}
ue('members').addEventListener('keydown',event=>{
  const member=event.target.closest('.ue_args')?.closest('[data-member]');
  if(member&&event.key==='Escape'){event.preventDefault();ue_edit(Number(member.dataset.member),false)}
});
function ue_inspect(i){
  const r=ue_items[i],addr=r.addr||parse_obj_ref(r.val)?.addr||String(r.val).match(/ @ 0x([\da-f]+)/i)?.[1];
  if(addr)open_object_ref(addr);
}
async function ue_apply(i,input){
  const r=ue_items[i],c=ue_active.component;
  const v=input.type==='checkbox'?input.checked:input.value;
  if(await update_script_field(c.addr,r.name,r.type,r.kind==='prop',v,c.ns,c.name,c.asm||c.a))ue_refresh();
}
async function ue_refresh(){
  const t=ue_active;
  if(!t?.component||t.busy||ue_items.some(r=>r.running||r.editing))return;
  t.busy=true;
  try{
    if(t.go){
      const d=await ue_api('scene/inspect?addr='+encodeURIComponent(t.go));
      const c=d.scripts?.find(x=>x.addr===t.component.addr);
      if(!c)throw Error('Component unavailable');
      t.component=c;
    }
    if(t===ue_active&&!ue_items.some(r=>r.running||r.editing))await ue_open(t);
  }catch(e){ue_log(e)}finally{t.busy=false}
}
setInterval(()=>{if(ue('auto').checked&&ue('members').getClientRects().length&&!document.hidden&&!ue('members').contains(document.activeElement))ue_refresh()},1200);

let ue_snapshot=null;
const ue_pins=[];
try{
  const saved=JSON.parse(localStorage.getItem('bnm.object.queries')||'[]');
  if(Array.isArray(saved))ue_pins.push(...saved.filter(p=>p&&typeof p.type==='string'&&typeof p.text==='string').slice(0,20));
}catch{}
function ue_bookmarks(){
  const select=ue('tools');
  while(select.options.length>6)select.remove(6);
  ue_pins.forEach((p,i)=>select.add(new Option(p.type+' / '+p.text,'saved'+i)));
}
ue_bookmarks();
async function ue_tool(action){
  if(action==='clear'){
    ue_pins.length=0;ue_bookmarks();
    try{localStorage.removeItem('bnm.object.queries');}catch{}
    return;
  }
  if(action.startsWith('saved')){
    const p=ue_pins[Number(action.slice(5))];
    ue('class').value=p.type;ue('contains').value=p.text;
    return ue_search();
  }
  if(!ue_target){ue('results').textContent='Search for a class first';return;}
  const type=(ue_target.ns?ue_target.ns+'.':'')+ue_target.name,text=ue('contains').value;
  if(action==='pin'){
    if(!ue_pins.some(p=>p.type===type&&p.text===text))ue_pins.unshift({type,text});
    ue_pins.splice(20);ue_bookmarks();
    try{localStorage.setItem('bnm.object.queries',JSON.stringify(ue_pins));}catch{}
    return;
  }
  if(action==='lua'){
    const source='local class = find_class('+calls_quote(type)+', '+calls_quote(ue_target.a||'')+')\nlocal filter = '+calls_quote(text.toLowerCase())+'\nfor _, obj in ipairs(scene.find_objects_of_type(class)) do\n    if is_valid(obj) and obj.name:lower():find(filter,1,true) then print(obj.name) end\nend';
    try{await navigator.clipboard.writeText(source);}catch{manual_copy('LuaBNM',source);}
    return;
  }
  const key=JSON.stringify([type,ue_target.a,text]);
  if(action==='compare'){
    if(ue_snapshot?.key!==key){ue_log('Take a snapshot with this class and filter first');return;}
    const t=ue_target;
    await ue_search(t);
    if(t!==ue_target||text!==ue('contains').value)return;
  }
  const counts=new Map();
  for(const i of ue_matches){const name=ue_hits[i].name;counts.set(name,(counts.get(name)||0)+1);}
  if(action==='snapshot'){
    ue_snapshot={key,counts};ue_log(type+' snapshot: '+ue_matches.length+' objects');return;
  }
  const diff=[];
  for(const name of new Set([...counts.keys(),...ue_snapshot.counts.keys()])){
    const delta=(counts.get(name)||0)-(ue_snapshot.counts.get(name)||0);
    if(delta)diff.push((delta>0?'+':'')+delta+' '+name);
  }
  ue_log(type+' changes by name: '+diff.length+'\n'+diff.slice(0,200).join('\n'));
}
let ue_matches=[];
function ue_results(page=0){
  const q=ue('contains').value.toLowerCase(),target=ue_target;
  if(!page)ue_matches=ue_hits.map((item,i)=>i).filter(i=>String(ue_hits[i].name).toLowerCase().includes(q));
  const size=80,first=page*size;
  const name=target?((target.ns?target.ns+'.':'')+target.name):'';
  const list=ue('results');
  list.innerHTML=`<div class="ue_line"><button onclick="ue_results(${page-1})" ${page?'':'disabled'}>‹</button>${ue_matches.length?first+1:0}–${Math.min(first+size,ue_matches.length)} / ${ue_matches.length}<button onclick="ue_results(${page+1})" ${first+size<ue_matches.length?'':'disabled'}>›</button><button onclick="ue_copy_results()">Copy TSV</button><button onclick="ue_bounds()">3D box</button></div>`+
  ue_matches.slice(first,first+size).map(i=>`<div class="ue_row" data-hit="${i}"><div>"${esc(ue_hits[i].name)}" (${ue_type(name)})</div></div>`).join('');
  list.scrollTop=0;
}
const highlight_defaults={width_multiplier:1,start_width:0.025,end_width:0.025,start_color:'#ff781f',end_color:'#ff781f',start_alpha:1,end_alpha:1};
function highlight_preferences_read(){
  let saved={};
  try{saved=JSON.parse(localStorage.getItem('bnm.highlight'))||{};}catch{}
  const values={...highlight_defaults};
  for(const name of ['width_multiplier','start_width','end_width','start_alpha','end_alpha']){
    const n=saved[name],min=name==='width_multiplier'?0.1:0,max=name==='width_multiplier'?10:name.endsWith('alpha')?1:2;
    if(typeof n==='number'&&Number.isFinite(n)&&n>=min&&n<=max)values[name]=n;
  }
  for(const name of ['start_color','end_color'])if(/^#[0-9a-f]{6}$/i.test(saved[name]||''))values[name]=saved[name];
  return values;
}
function highlight_style_code(values=highlight_preferences_read()){
  const rgba=(hex,alpha)=>'{'+[1,3,5].map(i=>parseInt(hex.slice(i,i+2),16)/255).concat(alpha).join(',')+'}';
  return 'highlight.settings({width_multiplier='+values.width_multiplier+',start_width='+values.start_width+',end_width='+values.end_width+',start_color='+rgba(values.start_color,values.start_alpha)+',end_color='+rgba(values.end_color,values.end_alpha)+'})';
}
function highlight_preferences_setup(){
  const form=document.getElementById('highlight_preferences'),status=document.getElementById('highlight_status');
  function fill(values){for(const [key,value] of Object.entries(values))form.elements[key].value=value;}
  fill(highlight_preferences_read());
  try{
    const saved=JSON.parse(localStorage.getItem('bnm.highlight'));
    if(saved&&typeof saved==='object'&&!Array.isArray(saved))status.textContent='Browser preferences loaded. Runtime state not checked.';
  }catch{status.textContent='Using defaults. Saved browser preferences could not be read.';}
  async function apply(){
    if(!form.reportValidity())return;
    const values={};
    for(const key of Object.keys(highlight_defaults))values[key]=key.endsWith('color')?form.elements[key].value:form.elements[key].valueAsNumber;
    const controls=[...form.querySelectorAll('button,input')];
    controls.forEach(el=>el.disabled=true);
    status.textContent='Applying…';
    const controller=new AbortController();
    const timeout=setTimeout(()=>controller.abort(),10000);
    try{
      const response=await ue_api('lua/exec',{code:highlight_style_code(values)+"\nprint('BNM_HIGHLIGHT_SETTINGS_OK')"},controller.signal);
      if(!String(response.output||'').includes('BNM_HIGHLIGHT_SETTINGS_OK')||/RuntimeError:|SyntaxError:|Error:/.test(response.output||''))throw Error(response.output||'No response from Unity');
      try{localStorage.setItem('bnm.highlight',JSON.stringify(values));status.textContent='Applied to current and future highlights.';}
      catch{status.textContent='Applied to active highlights; browser storage unavailable.';}
      return true;
    }catch(e){
      status.textContent=controller.signal.aborted?'Timed out waiting for Unity. Application could not be confirmed; browser preferences were not changed.':'Highlight settings: '+e.message+' Browser preferences were not changed.';
    }finally{
      clearTimeout(timeout);
      controls.forEach(el=>el.disabled=false);
    }
  }
  form.addEventListener('submit',e=>{e.preventDefault();apply();});
  document.getElementById('highlight_defaults').onclick=async()=>{const stored=highlight_preferences_read();fill(highlight_defaults);if(!await apply())fill(stored);};
}
async function run_highlight(button,expr){
  if(button.disabled)return;
  button.disabled=true;
  const title=button.textContent;
  button.textContent='…';
  try{
    const code=(expr.includes('highlight.stop()')?'':highlight_style_code()+'\n')+"print('BNM_BOUNDS',"+expr+")";
    const result=await ue_api('lua/exec',{code});
    const output=String(result.output||'');
    const count=output.match(/BNM_BOUNDS\s+(\d+)/);
    if(!count)throw Error(output||'No response from Unity');
    button.textContent=count[1]==='0'?'Cleared':'Highlighted '+count[1];
  }catch(e){
    button.textContent=title;
    notice('Highlight: '+e.message);
  }finally{
    setTimeout(()=>{button.textContent=title;button.disabled=false;},850);
  }
}
function highlight_one(button,address){
  const hex=String(address).replace(/^0x/i,'');
  if(!/^[a-f0-9]{1,16}$/i.test(hex))return notice('Invalid object address');
  return run_highlight(button,'highlight.object(wrap("0x'+hex+'"))');
}
function highlight_class(button){
  const name=(cur_ns?cur_ns+'.':'')+cur_cls;
  return run_highlight(button,'highlight.box('+calls_quote(name)+',"",64,'+calls_quote(cur_asm)+')');
}
function clear_highlight(button){
  return run_highlight(button,'(highlight.stop() or 0)');
}
async function ue_bounds(stop=false){
  if(!stop&&!ue_target)return;
  const name=stop?'':(ue_target.ns?ue_target.ns+'.':'')+ue_target.name;
  const code=stop?'highlight.stop()':highlight_style_code()+'\n'+"print('Boxes',highlight.box("+calls_quote(name)+','+calls_quote(ue('contains').value)+',16,'+calls_quote(ue_target.a||'')+'))';
  try{const response=await ue_api('lua/exec',{code});ue_log(response.output||'Bounds cleared');}
  catch(e){ue_log(e.message);}
}
function ue_copy_results(){
  if(!ue_target)return;
  const name=(ue_target.ns?ue_target.ns+'.':'')+ue_target.name;
  const text=ue_matches.map(i=>[name,ue_hits[i].name,ue_hits[i].addr].join('\t')).join('\n');
  if(navigator.clipboard)navigator.clipboard.writeText(text).catch(()=>manual_copy('Copy',text));else manual_copy('Copy',text);
}
ue('results').onclick=e=>{
  const node=e.target.closest('[data-hit]');
  if(!node)return;
  const item=ue_hits[node.dataset.hit];
  if(ue_target.name==='GameObject')inspect_go(item.addr);
  else ue_open({key:'r'+item.addr,label:'[R] '+ue_target.name+' "'+item.name+'"',go:item.go,name:item.name,component:{...ue_target,addr:item.addr}});
};
async function ue_search(type){
  const n=++ue_request;
  try{
    const query=ue('class').value.trim().split('.').pop()||ue('kind').value.replace('UnityObject','Object');
    const full=ue('class').value.trim();
    const choices=type?[type]:(await class_page_search({q:query},500)).filter(c=>c.name===query&&(!full.includes('.')||full===(c.ns?c.ns+'.':'')+c.name));
    if(n!==ue_request)return;
    if(choices.length!==1){ue_hits=[];ue_target=null;ue('results').textContent=choices.length?'Select a specific class from the list':'No matching class';return;}
    const t=choices[0];
    if(!t||n!==ue_request)return;
    const d=await ue_api('instances?'+new URLSearchParams({a:t.a,ns:t.ns||'',n:t.name}));
    if(n!==ue_request)return;
    ue_hits=d.instances||[];
    ue_target=t;
    ue_results();
  }catch(e){ue_log(e)}
}
function ue_popup(id,items,choose,left,top,width){
  const pop=ue(id);
  pop.hidden=!items.length;
  pop.style.left=left+'px';
  pop.style.top=top+'px';
  pop.style.width=width+'px';
  pop.innerHTML=items.map((s,i)=>`<div data-index="${i}" class="${i===0?'picked':''}">${id==='classes'?ue_type(s):esc(s)}</div>`).join('')+(items.length&&id==='popup'?'<footer>Up/Down to select, Enter to use, Esc to close</footer>':'');
  pop.index=0;
  pop.accept=i=>{pop.hidden=true;choose(i)};
  pop.onmousedown=e=>{e.preventDefault();if(e.target.dataset.index!=null)pop.accept(+e.target.dataset.index)};
}
function ue_keys(e,id){
  const p=ue(id);
  if(p.hidden||!['ArrowDown','ArrowUp','Escape','Enter','Tab'].includes(e.key))return false;
  e.preventDefault();
  e.stopPropagation();
  if(e.key==='Escape')p.hidden=true;
  else if(e.key==='Enter'||e.key==='Tab')p.accept(p.index);
  else{
    p.children[p.index].className='';
    p.index=(p.index+(e.key==='ArrowDown'?1:-1)+p.querySelectorAll('div[data-index]').length)%p.querySelectorAll('div[data-index]').length;
    p.children[p.index].className='picked';
    p.children[p.index].scrollIntoView({block:'nearest'});
  }
  return true;
}
let ue_timer;
ue('class').oninput=()=>{
  clearTimeout(ue_timer);
  const input=ue('class'),q=input.value.trim(),n=++ue_request;
  ue('classes').hidden=true;
  if(!q)return;
  ue_timer=setTimeout(async()=>{
    const types=(await class_page_search({q:q.split('.').pop()},q.includes('.')?200:8).catch(()=>[])).filter(t=>!q.includes('.')||((t.ns?t.ns+'.':'')+t.name).toLowerCase().startsWith(q.toLowerCase())).slice(0,8);
    if(n!==ue_request||document.activeElement!==input)return;
    const names=types.map(c=>(c.ns?c.ns+'.':'')+c.name);
    ue_popup('classes',names.map((n,i)=>n+' · '+types[i].a),i=>{input.value=names[i];ue_search(types[i])},input.offsetLeft,input.offsetTop+22,input.offsetWidth);
  },140);
};
ue('class').onkeydown=e=>{if(!ue_keys(e,'classes')&&e.key==='Enter')ue_search()};
ue('class').onblur=()=>ue('classes').hidden=true;
const ue_editor=ue('editor');
const ue_viewport=lua_viewport(ue_editor,ue('highlight'));
let ue_suggestion=0,ue_suggestion_timer=0;
function ue_sync(){ue_viewport.update();}
function ue_close_suggestion(){
  ++ue_suggestion;
  clearTimeout(ue_suggestion_timer);
  ue('popup').hidden=true;
}
function lua_editor_insert(editor,text,from,to){
  editor.focus({preventScroll:true});
  editor.setSelectionRange(from,to);
  let inserted=false;
  try{inserted=document.execCommand('insertText',false,text);}catch{}
  if(!inserted){
    editor.setRangeText(text,from,to,'end');
    editor.dispatchEvent(new InputEvent('input',{inputType:'insertText',data:text,bubbles:true}));
  }
}
ue_editor.addEventListener('scroll',ue_close_suggestion,{passive:true});
ue_editor.onblur=ue_close_suggestion;
ue_editor.addEventListener('compositionstart',ue_close_suggestion);
ue_editor.oninput=e=>{
  ue_sync();
  ue_close_suggestion();
  if(!ue('suggest').checked||e.isComposing||e.inputType==='insertFromPaste'||e.inputType==='insertFromDrop')return;
  const source=ue_editor.value,at=ue_editor.selectionStart;
  if(source.length>=ws_large_char_limit||ue_editor.selectionEnd!==at)return;
  ue_suggestion_timer=setTimeout(()=>ue_find_suggestion(source,at,ue_suggestion),110);
};
async function ue_find_suggestion(source,at,request){
  if(document.activeElement!==ue_editor||ws_is_large_text(source))return;
  const start=at>0?source.lastIndexOf('\n',at-1)+1:0,line=source.slice(start,at);
  const match=line.match(/(?:(\w+)[.:])?(\w*)$/);
  if(!match||!match[0])return;
  const words=match[1]?(await ac_class_members(ac_vars(source.slice(0,at))[match[1]]||match[1])).map(x=>x.t):[...lua_keywords,...lua_api_names];
  if(request!==ue_suggestion||ue_editor.value!==source||document.activeElement!==ue_editor||at!==ue_editor.selectionStart||at!==ue_editor.selectionEnd)return;
  const query=match[2].toLowerCase(),items=words.filter(x=>x.toLowerCase().startsWith(query)).slice(0,8);
  const w=Math.min(370,ue_editor.clientWidth);
  let row=0;
  for(let i=0;i<start;i++)if(source.charCodeAt(i)===10)row++;
  let col=0;
  for(const c of line)col+=c==='\t'?4-col%4:1;
  ue_popup('popup',items,i=>{
    lua_editor_insert(ue_editor,items[i],at-match[2].length,at);
    ue_close_suggestion();
  },Math.max(0,Math.min(ue_editor.clientWidth-w,5+col*ac.char_w-ue_editor.scrollLeft)),Math.max(0,Math.min(ue_editor.clientHeight-items.length*25-24,5+(row+1)*18-ue_editor.scrollTop)),w);
}
ue_editor.onkeydown=e=>{
  if(e.isComposing||e.keyCode===229)return;
  if(ue_keys(e,'popup'))return;
  if(e.ctrlKey&&e.code==='KeyR'&&ue('ctrl').checked){e.preventDefault();ue_compile();return}
  if(e.key==='Tab'||(e.key==='Enter'&&ue('indent').checked)){
    e.preventDefault();
    let text='    ';
    const at=ue_editor.selectionStart,source=ue_editor.value;
    if(e.key==='Enter'){
      const from=at>0?source.lastIndexOf('\n',at-1)+1:0,line=source.slice(from,at);
      text='\n'+line.match(/^[ \t]*/)[0]+(/(then|do|function.*\))[ \t]*$/.test(line)?'    ':'');
    }
    lua_editor_insert(ue_editor,text,at,ue_editor.selectionEnd);
  }
};
async function ue_compile(){
  try{const d=await ue_api('lua/exec',{code:ue_editor.value});ue_log(d.output||d.result||'OK')}catch(e){ue_log(e)}
}
function ue_reset(){ue_close_suggestion();ue_editor.value='';ue_sync();ue_editor.focus()}
function ue_file(){
  const url=URL.createObjectURL(new Blob([ue('log').innerText],{type:'text/plain'}));
  window.open(url,'_blank','noopener');
  setTimeout(()=>URL.revokeObjectURL(url),60000);
}
const ui_fonts={
  bundled:'"Explorer Sans",Arial,sans-serif',
  arial:'Arial,"Liberation Sans",Helvetica,sans-serif',
  system:'system-ui,sans-serif',
  mono:'Consolas,"Liberation Mono",monospace'
};
const ui_paths={
  scanner:'M3 9V3h6M15 3h6v6M21 15v6h-6M9 21H3v-6M2 12h20',
  scene:'M4 3h7v5H4zM7 8v11h6M7 13h6M13 11h7v4h-7zM13 17h7v4h-7z',
  code:'M7 6l-5 6 5 6M17 6l5 6-5 6M14 3l-4 18',
  inst:'M3 8l9-5 9 5-9 5zM3 12l9 5 9-5M3 16l9 5 9-5',
  ctrl:'M16 16l5 5M18 10a8 8 0 1 1-16 0 8 8 0 1 1 16 0M7 10h6M10 7v6',
  calls:'M2 12h5l3-9 4 18 3-9h5',
  loops:'M3 10V8a3 3 0 0 1 3-3h14m-4-4 4 4-4 4M21 14v2a3 3 0 0 1-3 3H4m4 4-4-4 4-4',
  lua:'M3 5l7 7-7 7M12 19h9',
  ftrack:'M5 4h5v16H5zM14 4h5v16h-5z',
  mgr:'M3 3h18v18H3zM3 9h18M10 9v12',
  signal:'M3 19v-2M9 19v-6M15 19V9M21 19V4',
  info:'M22 12a10 10 0 1 1-20 0 10 10 0 1 1 20 0M12 17v-6h-2M12 7v.5',
  settings:'M3 6h4m4 0h10M3 12h10m4 0h4M3 18h4m4 0h10M7 4h4v4H7zM13 10h4v4h-4zM7 16h4v4H7z',
  component:'M3 7l9-5 9 5v10l-9 5-9-5zM3 7l9 5 9-5M12 12v10',
  dump:'M12 2v13m-5-5 5 5 5-5M3 16v5h18v-5',
  file_add:'M4 3h10l6 6v12H4zM14 3v6h6M8 15h8M12 11v8',
  folder_add:'M2 5h8l2 3h10v13H2zM8 15h8M12 11v8',
  upload:'M12 16V3m-5 5 5-5 5 5M3 16v5h18v-5',
  refresh:'M20 7a9 9 0 1 0 1 8M20 3v5h-5',
  delete:'M4 7h16M9 7V3h6v4M6 7l1 14h10l1-14M10 10v7M14 10v7',
  rename:'M4 20l5-1 12-12-5-5L4 14zM14 4l5 5',
  preview:'M2 12s4-7 10-7 10 7 10 7-4 7-10 7S2 12 2 12zM15 12a3 3 0 1 1-6 0 3 3 0 1 1 6 0',
  close:'M5 5l14 14M19 5L5 19',
  up:'M12 20V4m-7 7 7-7 7 7',
  clear:'M4 4h16v16H4zM8 8l8 8M16 8l-8 8',
  menu:'M3 6h18M3 12h18M3 18h18',
  play:'M7 3l14 9-14 9z',
  stop:'M5 5h14v14H5z',
  save:'M3 3h15l3 3v15H3zM7 3v7h10V3M7 21v-7h10v7'
};
const google_icons={
  profiler:'M473.42-303.5Q516.76-305 537-336l220.78-343.78L418-456q-30 20.24-32 64.07-2 43.84 21.04 66.88 23.05 23.05 66.38 21.55Zm4.59-501.72q58.17 0 121.97 19.1t121.04 64.34l-59.41 42.74q-45-29.76-95.43-43.79-50.42-14.02-88.3-14.02-139.18 0-237.45 99.56-98.28 99.57-98.28 241.19 0 45.1 12.26 90.14 12.26 45.05 35.02 83.81h576.1q22.04-36 34.68-82.93Q812.85-352 812.85-398q0-41.04-12.02-88.95-12.03-47.9-43.79-88.9l44.74-59.17q38.96 56.72 58.2 114.89 19.24 58.17 21.24 116.13 1.76 60.46-12.37 114.38-14.12 53.93-41.59 99.73-13.19 24.43-27.87 30.15-14.67 5.72-36.39 5.72H192q-18.67 0-36.61-9.34-17.93-9.34-26.65-26.53-26.24-48.24-40.48-98.79-14.24-50.54-14.24-107.34 0-84.18 31.88-158.61t86.74-129.93q54.86-55.5 128.69-88.08t156.68-32.58Zm-5.66 333.87Z',
  native:'M377-377v-205h205v205H377Zm60-60h85v-85h-85v85Zm-81.07 325.85v-82.87h-93.78q-27.6 0-47.86-20.27-20.27-20.26-20.27-47.86v-93.78h-82.87v-62.71h82.87v-126.72h-82.87v-62.71h82.87v-93.78q0-27.7 20.27-48.03 20.26-20.34 47.86-20.34h93.78v-78.63h62.71v78.63h126.72v-78.63h62.71v78.63h93.78q27.7 0 48.03 20.34 20.34 20.33 20.34 48.03v93.78h78.63v62.71h-78.63v126.72h78.63v62.71h-78.63v93.78q0 27.6-20.34 47.86-20.33 20.27-48.03 20.27h-93.78v82.87h-62.71v-82.87H418.64v82.87h-62.71Zm345.92-151v-439.7h-439.7v439.7h439.7ZM480-480Z'
};
const symbols={scanner:'search',scene:'account_tree',code:'code',inst:'layers',ctrl:'zoom_in',calls:'monitor_heart',loops:'repeat',lua:'terminal',ftrack:'view_column',mgr:'dashboard',signal:'videocam',info:'info',settings:'settings',component:'deployed_code',dump:'download',file_add:'note_add',folder_add:'create_new_folder',upload:'upload_file',refresh:'refresh',delete:'delete',rename:'edit',preview:'visibility',close:'close',up:'arrow_upward',clear:'clear_all',menu:'menu',play:'play_arrow',stop:'stop',save:'save'};
if(document.fonts)document.fonts.load('500 20px "Material Symbols Outlined"','search').then(fonts=>{
  if(fonts.length)document.documentElement.classList.add('symbols-ready');
}).catch(()=>{});
function ui_icon(key){
  if(google_icons[key])return `<svg class="ui_icon" aria-hidden="true" viewBox="0 -960 960 960" style="fill:currentColor;stroke:none"><path d="${google_icons[key]}"/></svg>`;
  return ui_paths[key]?`<span aria-hidden="true" class="bnm-symbol">${symbols[key]}</span><svg class="ui_icon" aria-hidden="true" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linejoin="round" stroke-linecap="round"><path d="${ui_paths[key]}"/></svg>`:'';
}
function ws_action_icon(key,label){return ui_icon(key)+`<span class="ws-fallback">${label}</span>`;}
function ui_preferences(values){
  const form=document.getElementById('ui_preferences');
  const font=Object.keys(ui_fonts).includes(values.font)?values.font:'bundled';
  const size=[12,13,14,15,16].includes(Number(values.size))?Number(values.size):13;
  const icons=values.icons!==false;
  form.elements.font.value=font;
  form.elements.size.value=size;
  form.elements.icons.checked=icons;
  const root=document.documentElement;
  root.style.setProperty('--ui',ui_fonts[font]);
  root.style.setProperty('--ui_size',size+'px');
  root.classList.toggle('show_icons',icons);
  const status=document.getElementById('appearance-status');
  try{localStorage.setItem('bnm.appearance',JSON.stringify({font,size,icons}));status.textContent='';}
  catch{status.textContent='Browser storage unavailable. Changes apply only for this session.';}
  ac_measure();
  ue_viewport.metrics();
  ws_viewport.metrics();
}
function ui_setup(){
  const form=document.getElementById('ui_preferences');
  form.onchange=()=>ui_preferences({font:form.elements.font.value,size:form.elements.size.value,icons:form.elements.icons.checked});
  form.querySelector('button').onclick=()=>ui_preferences({});
  document.getElementById('inspector_home').insertAdjacentHTML('afterbegin',inspector_icon('ctrl'));
  for(const tab of main_tabs)tab.insertAdjacentHTML('afterbegin',tab.id==='tab-ctrl'?inspector_icon('ctrl'):ui_icon(tab.id.slice(4)));
  for(const [index,el] of [...document.querySelectorAll('.ue_title span')].entries())el.insertAdjacentHTML('afterbegin',el.closest('.insp')?inspector_icon('ctrl'):ui_icon(['scene','ctrl','lua','calls','inst'][index]));
  for(const el of document.querySelectorAll('[data-icon]'))el.insertAdjacentHTML('afterbegin',el.closest('.insp')?inspector_icon(el.dataset.icon):ui_icon(el.dataset.icon));
  for(const el of document.querySelectorAll('[data-ws-icon]'))el.insertAdjacentHTML('afterbegin',ui_icon(el.dataset.wsIcon));
  let saved;
  try{saved=JSON.parse(localStorage.getItem('bnm.appearance'))}catch{}
  ui_preferences(saved||{});
}
ui_setup();
highlight_preferences_setup();
try{if(localStorage.getItem('bnm.rewind.active')==='1')open_rewind_dump();}catch{}
window.addEventListener('pagehide',()=>{try{rewind_session?.postMessage({kind:'detach'});}catch{}});
window.addEventListener('pageshow',event=>{if(event.persisted)rewind_session?.postMessage({kind:'attach'});});

ue_setup();


</script>
<script>
(()=>{
const editor=document.getElementById('lua-editor')
const bar=document.createElement('button')
const mark=document.createElement('div')
bar.type='button'
bar.hidden=mark.hidden=true
bar.setAttribute('aria-live','polite')
bar.style.cssText='position:absolute;left:0;right:0;bottom:0;z-index:5;padding:6px 10px;border:0;background:#3a1518;color:#ffb4ab;font:12px var(--mono);text-align:left'
mark.style.cssText='position:absolute;left:0;right:0;height:21px;border-bottom:2px wavy #ff5449;box-sizing:border-box;pointer-events:none;z-index:4'
editor.parentNode.append(mark,bar)
let timer,line=0,run=0
const place=()=>{const top=10+(line-1)*21-editor.scrollTop;mark.style.top=top+'px';mark.hidden=!line||top<0||top>editor.clientHeight-21}
const check=async()=>{
const id=++run,code=editor.value
try{
const reply=await fetch('/api/lua/check',{method:'POST',body:JSON.stringify({code})})
const {error}=await reply.json()
if(id!==run||code!==editor.value)return
line=+(/^code:(\d+):/.exec(error)||[])[1]||0
bar.textContent=error.replace(/^code:/,'line ')
bar.hidden=!error
}catch{line=0;bar.hidden=true}
place()
}
const queue=()=>{clearTimeout(timer);line=0;bar.hidden=mark.hidden=true;timer=setTimeout(check,400)}
editor.addEventListener('input',queue)
editor.addEventListener('focus',queue)
editor.addEventListener('scroll',place)
bar.onclick=()=>{if(!line)return;editor.scrollTop=(line-3)*21;const start=editor.value.split('\n').slice(0,line-1).join('\n').length+(line>1);editor.focus();editor.setSelectionRange(start,start)}
})()
</script>
</body>
</html>)HTML";

}

std::string get_explorer_html(int asm_count) {
 std::string html = k_html_a;
 html += std::to_string(asm_count);
 html += k_html_b;
 return html;
}
