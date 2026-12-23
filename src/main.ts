import { Navigation } from './navigation'
import { flight } from './birds'
import { media } from './media'
import './style.css'
import { WebGLRenderer } from 'three'
import {
  Binoculars,
  Sun,
  Sunset,
  Snowflake,
  ChevronDown,
  ChevronLeft,
  ChevronRight,
  Plus,
  Minus,
  Scan,
  Volume2,
  VolumeX,
  Maximize,
  Minimize,
  Eye,
  EyeOff,
  SlidersHorizontal,
  MapPin,
  Info,
  Mountain,
  Map as MapIcon,
  X,
  Play,
  Pause,
  SkipForward,
  SkipBack,
  Bird,
  Check,
  Camera,
  ArrowRight,
  CircleHelp,
  Tag,
  Waves,
  BookOpen,
  Footprints,
} from 'lucide'
import { places, landmarks, coordinates, getFrame, weatherNames, type Weather } from './places'
import { Soundscape } from './audio'
import { View, snowfall } from './view'
import { Terrain } from './terrain'
import { clamp, mapUV } from './math'

const $ = <T extends HTMLElement = HTMLElement>(id: string) => document.getElementById(id) as T
const icons = {
  binoculars: Binoculars,
  sun: Sun,
  dusk: Sunset,
  snow: Snowflake,
  chevronDown: ChevronDown,
  chevronLeft: ChevronLeft,
  chevronRight: ChevronRight,
  plus: Plus,
  minus: Minus,
  scan: Scan,
  volume2: Volume2,
  volumeX: VolumeX,
  maximize: Maximize,
  minimize: Minimize,
  eye: Eye,
  eyeOff: EyeOff,
  slidersHorizontal: SlidersHorizontal,
  mapPin: MapPin,
  info: Info,
  mountain: Mountain,
  map: MapIcon,
  x: X,
  play: Play,
  pause: Pause,
  skipForward: SkipForward,
  skipBack: SkipBack,
  bird: Bird,
  check: Check,
  camera: Camera,
  arrow: ArrowRight,
  help: CircleHelp,
  tag: Tag,
  waves: Waves,
  book: BookOpen,
  footprints: Footprints,
}
type Icon = keyof typeof icons
function icon(name: Icon) {
  const shapes = icons[name].map(
    ([tag, attrs]) =>
      '<' +
      tag +
      ' ' +
      Object.entries(attrs)
        .map(([k, a]) => k + '="' + a + '"')
        .join(' ') +
      '/>',
  )
  return '<svg viewBox="0 0 24 24" aria-hidden="true">' + shapes.join('') + '</svg>'
}
document
  .querySelectorAll<HTMLElement>('[data-icon]')
  .forEach((el) => (el.outerHTML = icon(el.dataset.icon as Icon)))
const stage = $('stage'),
  park = $('park'),
  panel = $('panel'),
  film = $('film')
const canvas = $<HTMLCanvasElement>('world'),
  flakes = $<HTMLCanvasElement>('flakes'),
  fade = $<HTMLCanvasElement>('fade')
const bg = $<HTMLImageElement>('backdrop')
const audio = new Soundscape(),
  view = new View(),
  terrain = new Terrain()
let renderer: WebGLRenderer | undefined
try {
  renderer = new WebGLRenderer({
    canvas,
    antialias: true,
    alpha: false,
    powerPreference: 'high-performance',
  })
  renderer.setPixelRatio(Math.min(window.devicePixelRatio, 1.8))
} catch {
  canvas.hidden = true
}
let trail: import('./trail').Trail | undefined
let at = 0,
  weather: Weather = 'sun',
  active = places[0],
  loadId = 0,
  loading = false,
  mode: 'visit' | 'map' | 'trail' = 'visit'
let animate = !matchMedia('(prefers-reduced-motion: reduce)').matches,
  labels = true,
  clean = false
let soundChosen = false
let panelType = '',
  opener: HTMLElement | null = null
let messageTimer = 0,
  idleTimer = 0
const tour = { on: false, paused: false, time: 0, duration: 17 }
let marks: HTMLButtonElement[] = []
const imageCache = new Map<string, HTMLImageElement>()
const title = (el: HTMLElement, label: string, hint = label) => {
  el.ariaLabel = label
  el.dataset.hint = hint
}
function notice(message: string) {
  $('notice').textContent = message
  $('notice').hidden = false
  clearTimeout(messageTimer)
  messageTimer = window.setTimeout(() => ($('notice').hidden = true), 2700)
}
function resize() {
  renderer?.setSize(innerWidth, innerHeight, false)
  view.aspect = innerWidth / innerHeight
  flakes.width = innerWidth
  flakes.height = innerHeight
}
resize()
window.addEventListener('resize', resize)
for (let i = -90; i <= 450; i += 5) {
  const d = document.createElement('i')
  d.style.left = i * 2.12 + 'px'
  if (i % 15 === 0) d.className = 'mid'
  if (i % 45 === 0)
    d.innerHTML = '<b>' + ['N', 'NE', 'L', 'SE', 'S', 'SO', 'O', 'NO'][((i + 360) % 360) / 45] + '</b>'
  $('ticks').append(d)
}

function closePanel(focus = false) {
  if (panel.hidden) return
  panel.hidden = true
  panelType = ''
  panel.innerHTML = ''
  document.querySelectorAll('.chosen').forEach((el) => el.classList.remove('chosen'))
  if (opener?.hasAttribute('aria-expanded')) opener.setAttribute('aria-expanded', 'false')
  if (focus) opener?.focus({ preventScroll: true })
}
function showPanel(type: string, heading: string, body: string, overline = '') {
  closePanel()
  panelType = type
  opener = document.activeElement as HTMLElement
  if (opener?.matches('button')) opener.setAttribute('aria-expanded', 'true')
  panel.className = 'glass ' + type
  panel.ariaLabel = heading
  panel.innerHTML =
    '<button class="close" aria-label="Fechar">' +
    icon('x') +
    '</button>' +
    (overline ? '<div class="eyebrow">' + overline + '</div>' : '') +
    '<h2>' +
    heading +
    '</h2>' +
    body
  panel.hidden = false
  panel.scrollTop = 0
  const close = panel.querySelector('button')!
  close.onclick = () => closePanel(true)
  close.focus({ preventScroll: true })
}
function row(id: string, symbol: Icon, text: string, checked = false) {
  return (
    '<button class="row ' +
    (checked ? 'chosen' : '') +
    '" id="' +
    id +
    '">' +
    icon(symbol) +
    text +
    icon(checked ? 'check' : 'arrow') +
    '</button>'
  )
}
function mainButton(id: string, text: string, symbol: Icon = 'arrow') {
  return '<button class="row main" id="' + id + '">' + text + icon(symbol) + '</button>'
}
function info() {
  if (panelType === 'info') return closePanel()
  showPanel(
    'info',
    active.name,
    '<p>' +
      active.text +
      '</p>' +
      mainButton('tourStart', 'Começar passeio guiado', 'play') +
      row('photo', 'camera', 'Guardar cartão-postal'),
    active.area,
  )
  $('tourStart').onclick = startTour
  $('photo').onclick = postcard
}
function markInfo(i: number) {
  const name = view.frame.marks[i][0]
  const [text, stop] = landmarks[name]
  const go = stop !== undefined && stop !== at
  const type = 'landmark'
  if (marks[i].classList.contains('chosen')) return closePanel()
  showPanel(
    type,
    name,
    '<p>' +
      text +
      '</p>' +
      (go
        ? mainButton('goto', 'Visitar ' + places[stop].name)
        : mainButton('look', 'Ver de perto', 'scan')),
    active.name,
  )
  marks[i].classList.add('chosen')
  if (go) $('goto').onclick = () => visit(stop)
  else
    $('look').onclick = () => {
      closePanel()
      view.goal.set(view.frame.marks[i][1], view.frame.marks[i][2])
      view.targetZoom = 2.4
    }
}
function options() {
  if (panelType === 'settings') return closePanel()
  showPanel(
    'settings',
    'Sua visita',
    mainButton('tourStart', 'Começar passeio guiado', 'play') +
      row('photo', 'camera', 'Guardar cartão-postal') +
      row('showMap', 'map', 'Explorar mapa 3D') +
      '<hr>' +
      '<label class="adjust">' +
      icon('volume2') +
      'Volume<input id="volume" type="range" min="0" max="100" value="' +
      Math.round(audio.volume * 100) +
      '"></label>' +
      row('labels', 'tag', 'Pontos de interesse', labels) +
      row('motion', 'waves', 'Movimento ambiente', animate) +
      '<hr>' +
      row('help', 'help', 'Como explorar') +
      row('credits', 'book', 'Fontes e créditos'),
  )
  $('tourStart').onclick = startTour
  $('photo').onclick = postcard
  $('showMap').onclick = showMap
  $('help').onclick = help
  $('credits').onclick = credits
  $('volume').oninput = (e) => {
    audio.volume = Number((e.target as HTMLInputElement).value) / 100
    if (!audio.active && audio.volume > 0) toggleSound()
    else audio.setLevel()
  }
  function switchButton(id: string, on: boolean) {
    const el = $(id)
    el.ariaPressed = String(on)
    el.classList.toggle('chosen', on)
    el.lastElementChild!.outerHTML = icon(on ? 'check' : 'x')
  }
  switchButton('labels', labels)
  switchButton('motion', animate)
  $('labels').onclick = () => {
    labels = !labels
    switchButton('labels', labels)
  }
  $('motion').onclick = () => {
    animate = !animate
    switchButton('motion', animate)
  }
}
function help() {
  showPanel(
    'help',
    'Como explorar',
    '<p>Escolha Explorar livremente ou pressione W para entrar no mundo 3D. Ande com WASD, corra com Shift e pule com Espaço. Clique na paisagem para olhar com o mouse. Esc solta o cursor. M abre o mapa, T muda o clima e H oculta os controles.</p><p>Arraste a paisagem para olhar em volta. Use a roda do mouse ou dois dedos para aproximar. Um toque duplo aproxima ou volta à vista inicial.</p><p>Use as miniaturas para mudar de lugar. Toque nos nomes na paisagem para descobrir o que está vendo.</p><p>No mapa, arraste para girar. Segure Shift ao arrastar para deslocar a vista. Durante o voo, arraste para olhar para os lados.</p><hr><p class="fine">← → &nbsp; Mudar de lugar<br>+ / − &nbsp; Ajustar zoom<br>R &nbsp; Centralizar<br>S &nbsp; Som ambiente<br>H &nbsp; Esconder ou mostrar controles<br>M &nbsp; Mapa do vale<br>P &nbsp; Passeio guiado<br>C &nbsp; Guardar cartão-postal<br>F &nbsp; Tela cheia<br>Esc &nbsp; Voltar</p>' +
      mainButton('return', 'Voltar às opções'),
  )
  $('return').onclick = options
}
type Credit = { author: string; title: string; url: string; license: string; licenseUrl: string }
const sources: Promise<Record<string, Credit>> = fetch(media('images/credits.json')).then((r) =>
  r.json(),
)
async function credits() {
  const data = await sources
  const links = Object.values(data).map(
    (c) =>
      '<p class="fine"><a target="_blank" rel="noopener" href="' +
      c.url +
      '">' +
      c.title +
      '</a> · ' +
      c.author +
      ' · <a target="_blank" rel="noopener" href="' +
      c.licenseUrl +
      '">' +
      c.license +
      '</a></p>',
  )
  showPanel(
    'credits',
    'Fontes e créditos',
    '<p>Fotografias do Wikimedia Commons, reenquadradas e animadas sob as licenças indicadas. A vista de cada parada tem o alcance da foto original. As condições de luz e a neve são simulações, com fotos alternativas quando disponíveis.</p>' +
      links.join('') +
      '<hr><p>Relevo e áudio</p><p class="fine">Imagens aéreas do USGS, elevações do Mapzen. As posições e direções são aproximadas. A exploração a pé usa o mesmo relevo, com caminhos do NPS e hidrografia do USGS. A vegetação, as rochas, a água e a atmosfera são simulações com texturas da Poly Haven.</p><p class="fine">Pássaros de Yellowstone, NPS / Jennifer Jerrett. Vento em Bourne Woods, Robert EA Harvey, CC BY-SA 4.0. Córrego, jackthemurray, CC0. Ruído de cachoeira sintetizado.</p><p class="fine">Textos baseados no National Park Service. Projeto independente.</p><p><a target="_blank" rel="noopener" href="' +
      media('fontes.txt') +
      '">Lista completa de fontes</a></p>' +
      mainButton('return', 'Voltar às opções'),
  )
  $('return').onclick = options
}
function chooseWeather() {
  if (panelType === 'weather') return closePanel()
  const list = Object.keys(weatherNames) as Weather[]
  showPanel(
    'weather',
    'Ambiente',
    list.map((k) => row('w-' + k, k, weatherNames[k], weather === k)).join(''),
  )
  list.forEach((k) => ($('w-' + k).onclick = () => visit(at, k)))
}
async function toggleSound() {
  soundChosen = true
  const pending = audio.toggle()
  refreshSound()
  try {
    await pending
  } catch {
    notice('O áudio não carregou. Tente ativá-lo novamente.')
  }
  refreshSound()
}
function refreshSound() {
  $('walkSound').innerHTML = icon(audio.active ? 'volume2' : 'volumeX')
  const el = $('sound')
  el.innerHTML = icon(audio.active ? 'volume2' : 'volumeX')
  el.ariaPressed = String(audio.active)
  const label = audio.active ? 'Silenciar' : 'Ativar som'
  title(el, label + ' ambiente', label + ' (S)')
}
function cinema() {
  closePanel()
  clean = !clean
  park.classList.toggle('clean', clean)
  $('restore').hidden = !clean
  wake()
}
function wake() {
  if (!clean) return
  clearTimeout(idleTimer)
  $('restore').classList.remove('quiet')
  idleTimer = window.setTimeout(() => $('restore').classList.add('quiet'), 1700)
}
async function fullscreen() {
  try {
    if (document.fullscreenElement) await document.exitFullscreen()
    else if (park.requestFullscreen) await park.requestFullscreen()
    else notice('Use o menu do navegador para abrir em tela cheia.')
  } catch {
    notice('O navegador não permitiu a tela cheia.')
  }
}
if (!document.fullscreenEnabled) $('fullscreen').hidden = true
document.addEventListener('fullscreenchange', () => {
  const full = !!document.fullscreenElement
  $('fullscreen').innerHTML = icon(full ? 'minimize' : 'maximize')
  title($('fullscreen'), full ? 'Sair da tela cheia' : 'Tela cheia')
})
document.addEventListener('visibilitychange', () => audio.setLevel())

function startTour() {
  closePanel()
  if (clean) cinema()
  tour.on = true
  tour.time = 0
  pauseTour(false)
  park.classList.add('playing')
  $('tour').hidden = false
  updateTour()
  if (!soundChosen && audio.volume > 0) toggleSound()
}
function updateTour() {
  tour.time = 0
  $('caption').innerHTML = '<strong>' + active.name + '</strong>' + active.text
  $('count').textContent = at + 1 + ' / ' + places.length
}
function pauseTour(paused: boolean) {
  tour.paused = paused
  $('pause').innerHTML = icon(paused ? 'play' : 'pause')
  $('pause').ariaLabel = paused ? 'Continuar' : 'Pausar'
}
function endTour() {
  tour.on = false
  park.classList.remove('playing')
  $('tour').hidden = true
  view.reset()
}
function tourTick(dt: number) {
  if (!tour.on) return
  if (!tour.paused && !loading && !document.hidden) tour.time += dt
  document.querySelector<HTMLElement>('.progress span')!.style.width =
    (tour.time / tour.duration) * 100 + '%'
  if (tour.time >= tour.duration && !loading) {
    if (at === places.length - 1) endTour()
    else visit(at + 1)
  }
}

function transition() {
  if (!renderer || !view.frame || !animate) return
  render()
  fade.width = canvas.width
  fade.height = canvas.height
  fade.getContext('2d')!.drawImage(canvas, 0, 0)
  fade.style.transition = 'none'
  fade.style.opacity = '1'
  requestAnimationFrame(() =>
    requestAnimationFrame(() => {
      fade.style.transition = ''
      fade.style.opacity = '0'
    }),
  )
}
fade.ontransitionend = () => {
  fade.width = 1
  fade.height = 1
}
async function loadImage(key: string) {
  const cached = imageCache.get(key)
  if (cached) return cached
  const photo = new Image()
  photo.src = media('images/' + key + '.webp')
  await photo.decode()
  imageCache.set(key, photo)
  if (imageCache.size > 3) imageCache.delete(imageCache.keys().next().value!)
  return photo
}
function startLoading() {
  loading = true
  const token = ++loadId
  setTimeout(() => {
    if (loading && token === loadId) $('wait').hidden = false
  }, 320)
  return token
}
function finishLoading() {
  loading = false
  $('wait').hidden = true
}
async function visit(index: number, nextWeather = weather) {
  closePanel()
  index = (index + places.length) % places.length
  const place = places[index]
  const frame = getFrame(place, nextWeather)
  const token = startLoading()
  try {
    const photo = await loadImage(frame.image)
    if (token !== loadId) return
    transition()
    if (mode === 'trail') release()
    mode = 'visit'
    $('trailUI').hidden = true
    park.classList.remove('hiking')
    park.classList.remove('mapping', 'flying')
    $('mapUI').hidden = true
    at = index
    active = place
    weather = nextWeather
    view.change(frame, weather, photo)
    view.update(0, animate, null)
    bg.src = photo.src
    bg.alt = place.name
    audio.move(active, weather)
    $('area').textContent = active.area
    $('name').textContent = active.name
    $('height').textContent = active.alt + ' m'
    $('coords').textContent = coordinates(active)
    $('weather').innerHTML =
      icon(weather) + '<span>' + weatherNames[weather] + '</span>' + icon('chevronDown')
    $('weather').ariaLabel = 'Ambiente, ' + weatherNames[weather]
    Array.from(film.children).forEach((item, i) => (item.ariaCurrent = String(i === at)))
    film.children[at].scrollIntoView({
      behavior: animate ? 'smooth' : 'instant',
      block: 'nearest',
      inline: 'center',
    })
    marks = frame.marks.map(([text], i) => {
      const btn = document.createElement('button')
      btn.className = 'mark'
      btn.ariaLabel = text
      btn.innerHTML = '<label>' + text + '</label><span class="dot"></span>'
      btn.onclick = () => markInfo(i)
      return btn
    })
    $('points').replaceChildren(...marks)
    const [x, y] = mapUV(active.lat, active.lon)
    const scale = 5.8
    $('terrain').style.backgroundPosition =
      ((x * scale - 0.5) / (scale - 1)) * 100 +
      '% ' +
      (((y * scale * 5) / 7 - 0.5) / ((scale * 5) / 7 - 1)) * 100 +
      '%'
    if (tour.on) updateTour()
    if (renderer) bg.hidden = true
  } catch (err) {
    console.error(err)
    if (token === loadId) notice('Não foi possível carregar esta vista.')
  } finally {
    if (token === loadId) finishLoading()
  }
}

let navigation: Navigation | undefined
let wakeTimer = 0
function explain() {
  $('gameHelp').classList.remove('quiet')
  clearTimeout(wakeTimer)
  wakeTimer = window.setTimeout(() => $('gameHelp').classList.add('quiet'), 9200)
}
function changeClimate(w: Weather) {
  weather = w
  park.dataset.weather = w
  $('gameWeather').innerHTML = icon(w)
  trail!.climate(w)
}
async function walk() {
  if (!renderer) return notice('Ative o WebGL no navegador para caminhar.')
  if (mode === 'trail' || loading) return
  closePanel()
  if (clean) cinema()
  if (tour.on) endTour()
  if (!soundChosen && audio.volume > 0 && navigator.userActivation?.isActive) toggleSound()
  const token = startLoading()
  try {
    if (!trail) trail = new (await import('./trail')).Trail()
    await trail.load()
    if (token !== loadId) return
    navigation ??= new Navigation(trail, audio, notice)
    transition()
    changeClimate(weather)
    trail.spawn(at)
    $('lens').ariaPressed = 'false'
    refreshSound()
    renderer.shadowMap.enabled = true
    renderer.setPixelRatio(
      Math.min(devicePixelRatio, 1.25, Math.sqrt(2450000 / (innerWidth * innerHeight))),
    )
    mode = 'trail'
    park.classList.add('hiking')
    $('trailUI').hidden = false
    $('trailUI').classList.remove('immersive')
    navigation.close()
    navigation.update(performance.now(), weather)
    explain()
  } catch (err) {
    console.error(err)
    notice('Não foi possível carregar a exploração.')
  } finally {
    if (token === loadId) finishLoading()
  }
}
function release() {
  if (document.pointerLockElement) document.exitPointerLock()
  trail?.player?.stop()
  navigation?.close()
  if (renderer) {
    renderer.shadowMap.enabled = false
    renderer.setPixelRatio(Math.min(devicePixelRatio, 1.8))
  }
}
$('walk').onclick = walk
$('walkSound').onclick = toggleSound
$('gameFull').onclick = fullscreen
$('walkClose').onclick = () => visit(at)
$('gameWeather').onclick = () => {
  changeClimate(weather === 'sun' ? 'dusk' : weather === 'dusk' ? 'snow' : 'sun')
  notice(weatherNames[weather])
}
document.addEventListener('pointerlockchange', () => {
  const locked = document.pointerLockElement === stage
  $('trailUI').classList.toggle('locked', locked)
  $('lookHelp').textContent = locked
    ? 'Esc solta o mouse   ·   H oculta a interface   ·   T muda o clima   ·   C fotografa'
    : 'Clique na paisagem para controlar a câmera ou arraste para olhar em volta'
  if (!locked) trail?.player?.stop()
  if (mode === 'trail' && !navigation?.opened) explain()
})
document.addEventListener('mousemove', (e) => {
  if (mode === 'trail' && document.pointerLockElement === stage && !navigation?.opened)
    trail?.player.look(
      (e.movementX * 0.0022) / trail.camera.zoom,
      (e.movementY * 0.0022) / trail.camera.zoom,
    )
})
function lockCamera() {
  try {
    stage.requestPointerLock?.()?.catch(() => notice('Arraste para olhar em volta'))
  } catch {
    notice('Arraste para olhar em volta')
  }
}
window.addEventListener('blur', () => trail?.player?.stop())
window.addEventListener('keyup', (e) => trail?.player?.press(e.code, false))
function lens(value: number) {
  if (mode !== 'trail' || !trail || navigation?.opened) return
  trail.lens = clamp(value, 1, 5)
  $('lens').ariaPressed = String(trail.lens > 1)
}
$('lens').onclick = () => lens(trail!.lens > 1 ? 1 : 3.5)
function snapshot() {
  if (!trail || mode !== 'trail' || navigation?.opened) return
  render()
  const image = document.createElement('canvas')
  image.width = canvas.width
  image.height = canvas.height
  const c = image.getContext('2d')!
  c.drawImage(canvas, 0, 0)
  if (!flakes.hidden) c.drawImage(flakes, 0, 0, canvas.width, canvas.height)
  const save = document.createElement('a')
  save.download =
    'Yosemite - ' +
    $('localName').textContent +
    ' - ' +
    new Date().toISOString().slice(0, 19).replaceAll(':', '-') +
    '.jpg'
  save.href = image.toDataURL('image/jpeg', 0.97)
  save.click()
  $('shutter').animate([{ opacity: 0.56 }, { opacity: 0 }], { duration: 290 })
  notice('Foto salva')
}
$('shutterButton').onclick = snapshot
function resumeAmbience() {
  if (mode === 'trail' && !soundChosen && audio.volume > 0) toggleSound()
}
stage.addEventListener('pointerdown', resumeAmbience)
$('stick').addEventListener('pointerdown', resumeAmbience)
function gameKey(e: KeyboardEvent) {
  if (!trail || !navigation) return
  const key = e.code
  if (
    [
      'ShiftLeft',
      'ShiftRight',
      'KeyW',
      'KeyS',
      'KeyD',
      'KeyA',
      'Space',
      'ArrowUp',
      'ArrowDown',
      'ArrowLeft',
      'ArrowRight',
      'PageUp',
      'PageDown',
    ].includes(key)
  ) {
    e.preventDefault()
    resumeAmbience()
    if (!navigation.opened) trail.player.press(key, true)
    return
  }
  if (e.repeat) return
  if (key === 'KeyM') navigation.open()
  else if (key === 'Escape') {
    if (document.pointerLockElement) document.exitPointerLock()
    else if (navigation.opened) navigation.close()
    else if ($('trailUI').classList.contains('immersive')) $('trailUI').classList.remove('immersive')
    else navigation.open()
  } else if (key === 'KeyF') fullscreen()
  else if (key === 'KeyV') toggleSound()
  else if (key === 'KeyB') $('lens').click()
  else if (key === 'KeyC') snapshot()
  else if (key === 'KeyT') $('gameWeather').click()
  else if (key === 'KeyH' && !navigation.opened) $('trailUI').classList.toggle('immersive')
  else if (e.key === '?') explain()
}

async function showMap() {
  if (!renderer) return notice('Ative o WebGL no navegador para ver o relevo em 3D.')
  closePanel()
  if (clean) cinema()
  if (tour.on) endTour()
  const token = startLoading()
  try {
    await terrain.load((i) => visit(i))
    if (token !== loadId) return
    transition()
    mode = 'map'
    terrain.reset()
    terrain.update(0.01, view.aspect, at)
    $('mapUI').hidden = false
    park.classList.add('mapping')
    audio.move(active, weather, true)
    flightUi()
  } catch (err) {
    console.error(err)
    notice('Não foi possível abrir o mapa.')
  } finally {
    if (token === loadId) finishLoading()
  }
}
function flightUi() {
  park.classList.toggle('flying', terrain.flying)
  $('fly').innerHTML = terrain.flying
    ? icon('map') + 'Voltar ao mapa'
    : icon('bird') + 'Sobrevoar o vale'
}
function positionUI() {
  const bearing = active.bearing + (view.center.x - view.frame.center[0]) * 95
  $('heading').style.transform = 'rotate(' + bearing + 'deg)'
  $('ticks').style.transform = 'translateX(' + -bearing * 2.12 + 'px)'
  const show = labels && !tour.on && !clean
  $('points').hidden = !show
  const fall = view.frame.cascade
  if (fall) audio.pan((view.position(fall[0], fall[1])[0] - 0.5) * 1.4)
  if (!show) return
  const used: { x: number; y: number }[] = []
  const compact = innerWidth < 670 || innerHeight < 535
  marks.forEach((btn, i) => {
    const [, px, py] = view.frame.marks[i]
    const [u, v] = view.position(px, py)
    const x = u * innerWidth,
      y = v * innerHeight
    const stem = compact ? 24 : [54, 44, 57][i % 3]
    const visible = x > 19 && x < innerWidth - 22 && y > 88 && y < innerHeight - 80
    btn.hidden = !visible
    if (!visible) return
    btn.style.setProperty('--stem', stem + 'px')
    btn.style.transform = 'translate3d(' + Math.round(x) + 'px,' + Math.round(y) + 'px,0)'
    const collide = used.some((p) => Math.abs(x - p.x) < 113 && Math.abs(y - p.y) < 68)
    const label = btn.firstElementChild as HTMLElement
    label.hidden = collide || x < 64 || x > innerWidth - 70 || y < stem + 110
    if (!label.hidden) used.push({ x, y })
  })
}
function render() {
  if (mode === 'trail' && trail) {
    if (renderer) trail.render(renderer)
  } else if (mode === 'map') {
    renderer?.render(terrain.scene, terrain.camera)
  } else if (view.frame) {
    if (renderer) renderer.render(view.scene, view.camera)
    else {
      const { x, y, z, w } = view.rect
      bg.style.width = 100 / z + '%'
      bg.style.height = 100 / w + '%'
      bg.style.transform = 'translate(' + -100 * x + '%,' + -100 * y + '%)'
      bg.style.filter =
        weather === 'snow' ? 'saturate(.33)' : weather === 'dusk' ? 'sepia(.4) brightness(.8)' : ''
    }
  }
}
let last = performance.now()
function tick(now: number) {
  requestAnimationFrame(tick)
  if (document.hidden || now - last < 1000 / 65) return
  const dt = Math.min(0.1, (now - last) / 1000)
  last = now
  if (!view.frame) return
  if (mode === 'trail' && trail) {
    if (navigation?.opened) return
    if (trail.lens === 1 && $('lens').ariaPressed === 'true') $('lens').ariaPressed = 'false'
    view.time += animate ? dt : 0
    trail.update(dt, view.aspect, animate, (i) =>
      audio.footstep(i, trail!.player.wet, weather, trail!.world.trail),
    )
    navigation?.update(now, weather)
  } else if (mode === 'map') {
    const wasFlying = terrain.flying
    terrain.update(dt, view.aspect, at)
    if (wasFlying !== terrain.flying) flightUi()
  } else {
    tourTick(dt)
    view.update(dt, animate, tour.on && !tour.paused ? tour.time / tour.duration : null)
    positionUI()
  }
  const birds =
    mode === 'visit' &&
    animate &&
    weather !== 'snow' &&
    [0, 1, 4, 6].includes(at) &&
    view.time % 39 >= 3 &&
    view.time % 39 < 19
  flakes.hidden = !birds && (mode === 'map' || weather !== 'snow')
  if (birds) {
    const ctx = flakes.getContext('2d')!
    ctx.clearRect(0, 0, flakes.width, flakes.height)
    flight(view, ctx)
  } else if (!flakes.hidden) snowfall(flakes, view.time, view.rect.x * innerWidth)
  render()
}

async function postcard() {
  closePanel()
  const place = active,
    frame = view.frame
  const credit = (await sources)[frame.image]
  const card = document.createElement('canvas')
  card.width = 1800
  card.height = 1330
  const c = card.getContext('2d')!
  c.fillStyle = '#fbf6e8'
  c.fillRect(0, 0, 1800, 1330)
  render()
  const src = renderer ? canvas : bg
  const scale = Math.max(1680 / src.width, 1040 / src.height)
  c.save()
  c.beginPath()
  c.rect(60, 60, 1680, 1040)
  c.clip()
  c.drawImage(
    src,
    900 - (src.width * scale) / 2,
    580 - (src.height * scale) / 2,
    src.width * scale,
    src.height * scale,
  )
  if (!flakes.hidden)
    c.drawImage(
      flakes,
      900 - (src.width * scale) / 2,
      580 - (src.height * scale) / 2,
      src.width * scale,
      src.height * scale,
    )
  c.restore()
  c.fillStyle = '#233631'
  c.font = '500 72px Source'
  c.fillText(place.name, 62, 1200)
  c.font = '650 26px Manrope'
  c.fillText('YOSEMITE NATIONAL PARK     ·     CALIFÓRNIA', 65, 1254)
  c.textAlign = 'right'
  c.fillText(coordinates(place), 1736, 1193)
  c.font = '500 20px Manrope'
  c.fillText(
    'Foto de ' + credit.author + '   ·   ' + credit.license + '   ·   Recorte e efeitos digitais',
    1736,
    1255,
  )
  c.font = '500 14px Manrope'
  c.fillText(credit.url + '   ·   ' + credit.licenseUrl, 1736, 1283, 1050)
  const link = document.createElement('a')
  link.download = 'Yosemite - ' + place.name + '.jpg'
  link.href = card.toDataURL('image/jpeg', 0.95)
  link.click()
  notice('Cartão-postal criado')
}

places.forEach((p, i) => {
  const b = document.createElement('button')
  b.innerHTML =
    '<img src="' + media('images/' + p.sun.image + '-small.webp') + '" alt="" draggable="false">'
  title(b, p.name)
  b.onclick = () => visit(i)
  film.append(b)
})
$('settings').onclick = options
$('details').onclick = info
$('weather').onclick = chooseWeather
$('sound').onclick = toggleSound
$('hide').onclick = cinema
$('restore').onclick = cinema
$('fullscreen').onclick = fullscreen
$('map').onclick = showMap
$('mapClose').onclick = () => visit(at)
$('mapReset').onclick = () => {
  terrain.reset()
  flightUi()
}
$('fly').onclick = () => {
  if (terrain.flying) terrain.flying = false
  else terrain.startFlight()
  flightUi()
}
$('plus').onclick = () => view.scale(1.24)
$('minus').onclick = () => view.scale(1 / 1.24)
$('reset').onclick = () => view.reset()
$('prev').onclick = $('backTour').onclick = () => visit(at - 1)
$('next').onclick = $('skip').onclick = () => visit(at + 1)
$('pause').onclick = () => pauseTour(!tour.paused)
$('end').onclick = endTour
document.addEventListener('pointerdown', (e) => {
  if (!panel.hidden && !(e.target as HTMLElement).closest('#panel,#weather,#settings,#details,.mark'))
    closePanel()
})
const touches = new Map<number, [number, number]>()
function pinch() {
  const [[x1, y1], [x2, y2]] = Array.from(touches.values())
  return Math.max(1, Math.hypot(x1 - x2, y1 - y2))
}
function zoom(k: number, x: number, y: number) {
  if (mode === 'trail' && trail) return lens(trail.lens * k)
  if (mode === 'map') terrain.scale(k)
  else view.scale(k, x / innerWidth, y / innerHeight)
}
stage.onwheel = (e) => {
  e.preventDefault()
  if (!view.frame || tour.on) return
  zoom(Math.exp(-clamp(e.deltaY * (e.ctrlKey ? 0.01 : 0.0016), -0.6, 0.6)), e.clientX, e.clientY)
}
let prevTap = 0,
  travel = 0
stage.onpointerdown = (e) => {
  if (!view.frame || tour.on) return
  if (document.pointerLockElement) return
  stage.setPointerCapture(e.pointerId)
  touches.set(e.pointerId, [e.clientX, e.clientY])
  travel = touches.size > 1 ? 99 : 0
  wake()
}
stage.onpointermove = (e) => {
  wake()
  const prev = touches.get(e.pointerId)
  if (!prev) return
  const distance = touches.size === 2 ? pinch() : 0
  const dx = e.clientX - prev[0],
    dy = e.clientY - prev[1]
  travel += Math.hypot(dx, dy)
  touches.set(e.pointerId, [e.clientX, e.clientY])
  if (distance) zoom(pinch() / distance, e.clientX, e.clientY)
  else if (mode === 'trail')
    trail?.player.look((dx * 0.004) / trail.camera.zoom, (dy * 0.004) / trail.camera.zoom)
  else if (mode === 'map') terrain.drag(dx / innerWidth, dy / innerHeight, e.shiftKey)
  else view.drag(dx / innerWidth, dy / innerHeight)
}
stage.onlostpointercapture = (e) => touches.delete(e.pointerId)
stage.onpointerup = (e) => {
  touches.delete(e.pointerId)
  if (
    mode === 'trail' &&
    travel <= 6 &&
    e.pointerType === 'mouse' &&
    !document.pointerLockElement &&
    e.button === 0
  )
    lockCamera()
  if (travel > 6 || mode !== 'visit' || tour.on || !view.frame) return
  if (performance.now() - prevTap < 320) {
    if (view.targetZoom > 1.25) view.reset()
    else zoom(2, e.clientX, e.clientY)
    prevTap = 0
  } else prevTap = performance.now()
}
document.addEventListener('keydown', (e) => {
  if (e.metaKey || e.ctrlKey || e.altKey || !view.frame) return
  if (mode === 'trail') return gameKey(e)
  const key = e.key.toLowerCase()
  if (key === 'escape') {
    if (!panel.hidden) closePanel(true)
    else if (tour.on) endTour()
    else if (clean) cinema()
    else if (mode === 'map') {
      if (terrain.flying) {
        terrain.flying = false
        flightUi()
      } else visit(at)
    }
    return
  }
  if (e.target instanceof HTMLInputElement) return
  if (key === 'w' && mode === 'visit' && !e.repeat) return void walk()
  if (key === 'f') fullscreen()
  else if (key === 's') toggleSound()
  else if (key === 'm') {
    if (mode === 'map') visit(at)
    else showMap()
  } else if (mode === 'map') {
    if (key === 'r') {
      $('mapReset').click()
    }
    if (key === '+' || key === '=') terrain.scale(1.15)
    if (key === '-') terrain.scale(0.87)
  } else if (key === 'p') tour.on ? endTour() : startTour()
  else if (key === ' ' && tour.on) {
    e.preventDefault()
    pauseTour(!tour.paused)
  } else if (key === 'arrowleft' || key === 'arrowright') {
    e.preventDefault()
    visit(at + (key === 'arrowleft' ? -1 : 1))
  } else if (!tour.on) {
    if (key === 'h') cinema()
    if (key === 'r') view.reset()
    if (key === 'c') postcard()
    if (key === '+' || key === '=') view.scale(1.17)
    if (key === '-') view.scale(1 / 1.17)
    if (key === '?') help()
  }
})
visit(0).then(() => {
  if (location.hash === '#jogar') walk()
})
requestAnimationFrame(tick)
