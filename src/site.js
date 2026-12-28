// ---------- сайт: игры внутри нет, её файл выбирает пользователь ----------
let game=null;
const isGame=b=>b.length===98592&&[0x8C,0xD8,0x50,0x33,0xDB,0x53].every((x,i)=>b[i]===x); // размер и первые команды игры
function ask(){$('ttl').textContent='Выберите игру';$('msg').textContent='Нужен файл elite.bin. Можно перетащить его сюда. Он останется в этом браузере и никуда не отправится.';$('pick').textContent='Выбрать файл'}
async function insert(f){if(!f)return;const b=f.size===98592&&new Uint8Array(await f.arrayBuffer());if(!b||!isGame(b)){if(!on)fail('Это не elite.bin: нужен распакованный образ памяти, 98 592 байта.');return}game=b;put('exe',b);$('pick').textContent='Запустить';start()}
const file=document.createElement('input');file.type='file';file.accept='.bin';file.id='file';file.hidden=true;document.body.append(file);
file.onchange=()=>{insert(file.files[0]);file.value=''};
$('pick').onclick=()=>game?start():file.click();
$('reset').onclick=()=>{if(game)start()};
addEventListener('dragover',e=>e.preventDefault());addEventListener('drop',e=>{e.preventDefault();insert(e.dataTransfer.files[0])});
ask();
open.then(async()=>{const b=await get('exe');if(b&&isGame(b)&&!game){game=b;$('ttl').textContent='Elite, 1987';$('msg').textContent='Игра на месте. Нажмите «Запустить».';$('pick').textContent='Запустить'}});
