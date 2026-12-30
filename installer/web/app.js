const $=id=>document.getElementById(id);
const {invoke}=window.__TAURI__.core;
const strings={
 en:{folder:'Location',install:'Installation',ready:'Ready',path:'Destination folder',theme:'Switch theme',browse:'Choose folder',
 title:['Install FreesmLauncher','Installing…','Ready to play'],desc:['Java and Horizon in one launcher. Choose an empty folder or update an existing installation. Your profiles and worlds stay in UserData.','Keep this window open until the installation finishes.','Add your Microsoft or Ely.by account, then select a Java or Rust instance.'],
 action:['Install','Installing…','Open launcher'],verify:'Checking SHA-256',unpack:'Unpacking files',save:'Saving changes',error:'Could not finish',close:'Close',pathError:'Choose an absolute folder path.',occupied:'That folder contains other files. Select an empty folder.',package:'The installer is incomplete or damaged. Download it again.',info:'Windows x64  ·  WebView2',done:'Installed in'},
 ru:{folder:'Папка',install:'Установка',ready:'Готово',path:'Папка установки',theme:'Сменить тему',browse:'Выбрать папку',
 title:['Установка FreesmLauncher','Устанавливаем…','Можно играть'],desc:['Java и Horizon в одном лаунчере. Выберите пустую папку или обновите установленную версию. Профили и миры сохранятся в UserData.','Оставьте окно открытым до завершения установки.','Добавьте аккаунт Microsoft или Ely.by и выберите сборку Java или Rust.'],
 action:['Установить','Устанавливаем…','Запустить'],verify:'Проверяем SHA-256',unpack:'Распаковываем файлы',save:'Сохраняем изменения',error:'Не удалось завершить',close:'Закрыть',pathError:'Укажите полный путь к папке.',occupied:'В папке есть другие файлы. Выберите пустую папку.',package:'Повреждён установщик. Скачайте его заново.',info:'Windows x64  ·  WebView2',done:'Установлено в'}
};
let lang=navigator.language.startsWith('ru')?'ru':'en', step=0, pct=0;
const reduce=matchMedia('(prefers-reduced-motion: reduce)');
const dark=matchMedia('(prefers-color-scheme: dark)');
function palette(value){
 document.body.dataset.mode=value?'dark':'light';
 $('theme').textContent=value?'\ue3b6':'\ue3b5';
}
palette(dark.matches);
$('theme').onclick=()=>palette(document.body.dataset.mode!=='dark');
$('language').onclick=()=>{ lang=lang==='ru'?'en':'ru'; render(); };
function progress(){
 const s=strings[lang];
 document.querySelector('progress').value=pct;
 $('percent').textContent=(pct<30?s.verify:pct<99?s.unpack:s.save)+'  ·  '+pct+'%';
}
function render(){
 const s=strings[lang]; document.documentElement.lang=lang;
 document.querySelectorAll('[data-t]').forEach(n=>n.textContent=s[n.dataset.t]);
 document.querySelectorAll('.step').forEach((n,i)=>{n.classList.toggle('active',i===step);n.classList.toggle('complete',i<step);});
 $('counter').textContent='0'+(step+1)+' / 03';
 $('language').textContent=lang==='ru'?'EN':'RU';
 for(const id of ['theme','browse']) {$(id).title=s[id]; $(id).setAttribute('aria-label',s[id]);}
 $('title').textContent=s.title[step]; $('desc').textContent=s.desc[step];
 $('actionText').textContent=s.action[step]; $('action').disabled=step===1;
 $('location').hidden=step!==0; $('meter').hidden=step!==1; $('summary').hidden=step!==2;
 $('summary').textContent=s.done+' '+$('path').value;
 $('message').textContent=s.info; progress();
 if(!reduce.matches) for(let n of [document.querySelector('section'),$('actionText')])
 n.animate([{opacity:0,transform:'translateY(6px)',filter:'blur(3px)'},{opacity:1,transform:'translateY(0)',filter:'blur(0px)'}],{duration:150,easing:'cubic-bezier(.31,.94,.34,1)'});
}
function error(e,anchor){
 const s=strings[lang], msg=String(e);
 $('detail').textContent=msg==='path'?s.pathError:msg==='occupied'?s.occupied:msg==='package'?s.package:msg;
 const dialog=document.querySelector('dialog');dialog.showModal();
 const a=anchor.getBoundingClientRect(),d=dialog.getBoundingClientRect();
 dialog.style.transformOrigin=(a.x+a.width/2-d.x)+'px '+(a.y+a.height/2-d.y)+'px';
 if(!reduce.matches) dialog.animate([{opacity:0,transform:'scale(.88)'},{opacity:1,transform:'scale(1)'}],{duration:500,easing:'cubic-bezier(.38,1.21,.22,1)'});
}
$('browse').onclick=async()=>{try{const p=await invoke('choose');if(p)$('path').value=p;}catch(e){error(e,$('browse'));}};
$('action').onclick=async()=>{
 if(step===1)return;
 try{
  if(step===2){await invoke('launch');await window.__TAURI__.window.getCurrentWindow().close();return;}
  const path=$('path').value.trim(); if(!path)throw 'path';
  step=1;pct=0;render();
  await invoke('install',{path}); step=2;render();
 }catch(e){if(step!==2)step=0;render();error(e,$('action'));}
};
document.querySelectorAll('button').forEach(b=>b.addEventListener('pointerdown',e=>{
 if(reduce.matches)return;
 let dot=document.createElement('i');let rect=b.getBoundingClientRect();dot.style.left=e.clientX-rect.x+'px';dot.style.top=e.clientY-rect.y+'px';
 b.append(dot);dot.addEventListener('animationend',()=>dot.remove(),{once:true});
}));
async function init(){
 render();$('action').disabled=true;
 try{
 await window.__TAURI__.event.listen('progress',e=>{pct=e.payload;progress();});
 $('path').value=await invoke('default_path'); $('action').disabled=false;
 }catch(e){error(e,$('action'));}
}
init();
