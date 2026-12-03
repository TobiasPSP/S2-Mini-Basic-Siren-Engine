#pragma once
constexpr char Page[] = R"HTML(
<!doctype html>
<html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Standalone Player</title>
<style>
:root{color-scheme:dark;font:16px/1.5 system-ui,sans-serif;background:#101419;color:#eef6fa}
body{margin:0;min-height:100svh;display:grid;place-items:center;padding:1rem;box-sizing:border-box}
main{width:min(100%,32rem);box-sizing:border-box;padding:clamp(1.5rem,5vw,3rem);background:#19212a;border:1px solid #354450;border-radius:20px;text-align:center}
h1{font-size:clamp(1.7rem,5vw,2.4rem);line-height:1.15;margin:0}
p{min-height:1.6em;color:#b1c2cf}
button{width:100%;margin-top:1rem;padding:1rem;border-radius:12px;border:0;background:#77dcc7;color:#102522;font:700 1.15rem system-ui;cursor:pointer}
button[data-stop]{background:#ffabab;color:#371315}
button:disabled{opacity:.55;cursor:default}
button:focus-visible{outline:2px solid white;outline-offset:4px}
</style>
<main><h1>Standalone Player</h1><p id="status" role="status">Connecting…</p><button id="toggle" disabled>Play</button></main>
<script>
const statusText=document.getElementById('status'),button=document.getElementById('toggle');
const labels=['Ready','Playing','Finishing current loop','Audio unavailable'];
let pending=false,state=0,generation=0;
function render(message){
 statusText.textContent=message||labels[state];
 button.textContent=state===1||state===2?'Stop':'Play';
 button.toggleAttribute('data-stop',state===1||state===2);
 button.disabled=!!message||pending||state>=2;
}
async function request(path,options){
 const response=await fetch(path,{cache:'no-store',signal:AbortSignal.timeout(2200),...options});
 if(!response.ok)throw Error();
 return (await response.json()).state;
}
async function poll(){
 if(!pending){
  const before=generation;
  try{const next=await request('/state');if(before===generation){state=next;render()}}
  catch{if(before===generation)render('Connection lost')}
 }
 setTimeout(poll,400);
}
button.onclick=async()=>{
 if(pending)return;
 pending=true;generation++;render();
 try{state=await request('/toggle',{method:'POST',headers:{'X-Player-Control':'1'}});pending=false;render()}
 catch{pending=false;render('Could not confirm command')}
};
poll();
</script></html>
)HTML";
