// Embed pairs of real --render and --elements frames, preserving their pixels.
import { readFileSync, writeFileSync } from 'node:fs'
import { join } from 'node:path'

const living = process.argv[2] === '--living'
const [left, right] = living ? ['2.3', '2.4'] : ['2.2', '2.3']
const [before, after, output = 'capturas/Yosemite-' + right + '.html'] = process.argv.slice(living ? 3 : 2)
if (!before || !after) throw new Error('node scripts/compare.mjs [--living] <before> <after> [output.html]')
const frames = (living ? [
  ['forest','Pinheiral','0','Veja o tronco caído no primeiro plano. O solo recebe a sombra dos galhos e luz refletida nas superfícies ao redor.'],
  ['needles','Entre as copas','0','Com a câmera apontada para cima, procure as ramificações contra o céu. O vento move os galhos a partir do tronco.'],
  ['herd','El Capitan Meadow','3','Três veados-mula ocupam o prado. No aplicativo, observe o que acontece quando você se aproxima.'],
  ['portrait','O macho do grupo','3','A mesma encosta, vista de perto. Use B para observar os cervos de longe.'],
  ['granite','Na base de Vernal Fall','9','Compare as bordas, as rachaduras e o brilho úmido dos blocos atingidos pelos respingos.'],
  ['timber','Madeira caída','0','Aproxime-se do tronco bifurcado e observe as diferenças entre a casca, a madeira exposta e a superfície gasta.'],
  ['bank','Valley View','2','Observe a silhueta das árvores e como os galhos aparecem também no reflexo do rio.'],
  ['dusk','Curry Village','8','No mesmo entardecer, veja as cores sob as varandas e junto às janelas. A tecla I alterna a luz indireta no jogo.']
] : [
  ['place5','Vernal Fall','6','A queda se abre em canais. Observe o relevo do paredão à esquerda e a espuma entre as pedras.'],
  ['woods','Entre os pinheiros','1','Repare nas faixas pretas dos troncos à esquerda, nos galhos ao fundo e na luz entre as árvores.'],
  ['place1','Valley View','2','Siga a margem oposta até a borda da imagem. As moitas chegam mais longe e o reflexo acompanha a curva do rio.'],
  ['place2','El Capitan','3','Na base da parede, as copas fazem sombra sobre a vegetação baixa. A rocha distante conserva o enquadramento.'],
  ['place8','Mist Trail','9','Veja onde a cortina de água se rompe e a névoa sobe ao encontrar o granito.'],
  ['camp','Curry Village','8','Ao entardecer, os chalés têm cortinas, venezianas e luzes de intensidades diferentes. Compare também a campainha.'],
  ['tents','Acampamento','8','As dobras da lona, as varandas e os objetos de uso cotidiano dão escala às tendas.'],
  ['snow','Primeira neve','8','O mesmo caminho em outra estação. Observe as sombras nos degraus e os arbustos cobertos pela neve.']
]).map(([id, title, key, note]) => ({
  title, key, note, images: [before, after].map(dir =>
    'data:image/jpeg;base64,' + readFileSync(join(dir, id + '.jpg')).toString('base64'))
}))

const html = `<!doctype html>
<html lang="pt-BR"><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>Yosemite · Antes e depois</title>
<style>
*{box-sizing:border-box}body{background:#0e1b1b;color:#f4f1e6;margin:0;font:15px/1.48 -apple-system,BlinkMacSystemFont,Arial,sans-serif}
main{width:min(95vw,1480px,calc(129vh + 64px));margin:auto;padding:24px 0}
header,footer,.tools,.row,.nav{display:flex;align-items:center;gap:12px}header,footer,.row{justify-content:space-between}
.eyebrow,.tag,#counter{font:600 11px/1.4 -apple-system,Arial,sans-serif;letter-spacing:2px;text-transform:uppercase;color:#e2bc81}
h1{font:normal clamp(28px,4vw,50px)/1.16 Georgia,serif;margin:3px 0 14px}
button,select{border:1px solid #57706c;border-radius:8px;color:inherit;background:#192e2c;padding:10px 14px;font:inherit;cursor:pointer}
button:hover,button:focus-visible,select:hover{background:#33524e}
.nav button{font-size:20px;line-height:1;padding:10px 15px}
#scene{border-radius:12px;overflow:hidden;position:relative;touch-action:pan-y;user-select:none;background:#0c1616;--split:48%}
img{display:block;width:100%;height:100%;pointer-events:none}
#old{position:absolute;inset:0;clip-path:inset(0 calc(100% - var(--split)) 0 0)}
#seam{position:absolute;top:0;bottom:0;left:var(--split);width:2px;background:#fff8e7;box-shadow:0 0 4px #0006}
#seam:before{content:'‹   ›';font:24px/39px Georgia,serif;display:block;position:absolute;top:50%;left:50%;transform:translate(-50%,-50%);background:#fff9e8;color:#10332e;width:42px;height:42px;text-align:center;border-radius:50%;box-shadow:0 2px 9px #0005;white-space:pre}
#split{margin:0;width:100%;height:100%;inset:0;opacity:0;position:absolute;cursor:ew-resize}
#scene:focus-within{outline:2px solid #ffcc85;outline-offset:3px}
.tag{position:absolute;top:15px;background:#10201fe6;border-radius:5px;padding:7px 11px;color:white;letter-spacing:1px}
.left{left:15px}.right{right:15px}
.row{margin-top:14px}.row p{max-width:73ch;margin:0}.tools{gap:6px}
.hint,footer,.hint a,footer a{color:#a8bfba;font-size:12px}
footer{margin-top:14px;gap:5px;flex-wrap:wrap;border-top:1px solid #354541;padding-top:10px}
@media(max-width:760px){header,.row{align-items:flex-start;flex-direction:column}.nav{margin-bottom:12px}.nav,select{max-width:100%}.nav{gap:7px}select{padding:9px 7px;max-width:50vw}h1{margin-bottom:0}.tag{font-size:9px;padding:5px;top:6px}.left{left:6px}.right{right:6px}.tools button{padding:8px;font-size:13px}#seam:before{font-size:18px;line-height:29px;height:32px;width:32px}}
</style>
<main><header><div><div class="eyebrow">Yosemite Simulator · Metal</div><h1 id="title"></h1></div>
<div class="nav"><span id="counter"></span><button id="prev" aria-label="Vista anterior">←</button>
<select id="scenes" aria-label="Escolher vista"></select><button id="next" aria-label="Próxima vista">→</button></div></header>
<div id="scene"><img id="fresh"><img id="old"><span id="seam"></span>
<div class="tag left">Antes · ${left}</div><div class="tag right">Depois · ${right}</div>
<input type="range" aria-label="Porcentagem da vista anterior" id="split" min="0" max="100" step=".1" value="48"></div>
<div class="row"><p id="note" aria-live="polite"></p><div class="tools"><button data-at="100">Antes</button><button data-at="50">Dividir</button><button data-at="0">Depois</button></div></div>
<footer><span>Arraste a divisória sobre a imagem. Cada par usa o mesmo enquadramento no aplicativo.</span>
<a href="https://github.com/felipelmc/yosemite-simulator/blob/v${right}.0/public/fontes.txt">Fontes e licenças · Felipe Lamarca</a></footer></main>
<script>
const frames=${JSON.stringify(frames)}
const el=id=>document.getElementById(id), select=el('scenes'), slider=el('split')
let index=0
function cut(percent){
  slider.value=percent
  el('scene').style.setProperty('--split',percent+'%')
  document.querySelector('.left').hidden=percent<23
  document.querySelector('.right').hidden=percent>77
  el('seam').hidden=percent==0||percent==100
}
function show(i){
  index=(i+frames.length)%frames.length
  const f=frames[index]
  select.value=index
  el('counter').textContent=String(index+1).padStart(2,'0')+' / '+String(frames.length).padStart(2,'0')
  el('title').textContent=f.title
  el('note').textContent=f.note
  el('old').src=f.images[0]
  el('fresh').src=f.images[1]
  el('old').alt=f.title+' na versão ${left}'
  el('fresh').alt=f.title+' na versão ${right}'
}
frames.forEach((f,i)=>select.add(new Option(f.title,i)))
select.onchange=()=>show(+select.value)
slider.oninput=()=>cut(slider.value)
document.querySelectorAll('[data-at]').forEach(b=>b.onclick=()=>cut(+b.dataset.at))
el('prev').onclick=()=>show(index-1)
el('next').onclick=()=>show(index+1)
show(0)
</script></html>`
writeFileSync(output, html)
