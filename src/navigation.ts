import type { Trail } from './trail'
import { nearestPlace, spawns, W, D } from './world'
import { places, type Weather } from './places'
import type { Soundscape } from './audio'

const $ = (id: string) => document.getElementById(id)!
const canvas = (id: string) => $(id) as HTMLCanvasElement
type Destination = { x: number; z: number; name: string; index?: number }
const distance = (m: number) =>
  m >= 1000 ? (m / 1000).toFixed(2).replace('.', ',') + ' km' : Math.floor(m) + ' m'
function place(id: string, { x, z }: { x: number; z: number }) {
  const el = $(id)
  el.style.left = (x / W) * 100 + '%'
  el.style.top = (z / D) * 100 + '%'
}
export class Navigation {
  private selected?: Destination
  private goal?: Destination
  private next = 0
  private chart = canvas('atlasImage')
  private mini = canvas('miniMap').getContext('2d')!
  private rivers = new Path2D()
  private paths = new Path2D()
  constructor(
    private game: Trail,
    private audio: Soundscape,
    private announce: (s: string) => void,
  ) {
    const r = game.world.routes
    for (let i = 0; i < r.length;) {
      const pen = r[i++] ? this.rivers : this.paths
      const n = r[i++]
      pen.moveTo(r[i++], r[i++])
      for (let j = 1; j < n; j++) pen.lineTo(r[i++], r[i++])
    }
    const ctx = this.chart.getContext('2d')!
    ctx.drawImage(game.relief, 0, 0, this.chart.width, this.chart.height)
    ctx.fillStyle = '#0b282c30'
    ctx.fillRect(0, 0, this.chart.width, this.chart.height)
    ctx.scale(this.chart.width / W, this.chart.height / D)
    this.drawRoutes(ctx, 16)
    spawns.forEach((point, index) => {
      const b = document.createElement('button')
      b.id = 'stop-' + index
      b.innerHTML = '<span>' + places[index].name + '</span>'
      b.onclick = () => this.select({ ...point, index, name: places[index].name })
      $('atlasSpots').append(b)
      place(b.id, point)
    })
    $('gameTicks').innerHTML = $('ticks').innerHTML
    $('radar').onclick = $('gameMap').onclick = () => this.open()
    $('atlasClose').onclick = () => this.close()
    this.chart.onclick = (e) => {
      const rect = this.chart.getBoundingClientRect()
      const xy = game.world.landing(
        (W * (e.clientX - rect.left)) / rect.width,
        (D * (e.clientY - rect.top)) / rect.height,
      )
      this.select({ ...xy, name: 'Ponto no mapa' })
    }
    $('travel').onclick = () => {
      const to = this.selected
      if (!to) return
      if (to.index !== undefined) game.spawn(to.index)
      else game.travel(to.x, to.z, game.player.bearing)
      this.goal = undefined
      this.close()
      this.announce(to.name)
    }
    $('setTarget').onclick = () => {
      this.goal = this.goal === this.selected ? undefined : this.selected
      this.close()
    }
    const stick = $('stick'),
      knob = stick.firstElementChild as HTMLElement
    const p = game.player
    const handle = (e: PointerEvent) => {
      const rect = stick.getBoundingClientRect()
      const dx = e.clientX - rect.left - rect.width / 2,
        dy = e.clientY - rect.top - rect.height / 2
      const f = 1 / Math.max(1, Math.hypot(dx, dy) / 43)
      knob.style.transform = 'translate(' + dx * f + 'px,' + dy * f + 'px)'
      p.stickX = (dx * f) / 34
      p.stickY = (-dy * f) / 34
    }
    stick.onpointerdown = (e) => {
      stick.setPointerCapture(e.pointerId)
      handle(e)
    }
    stick.onpointermove = (e) => {
      if (stick.hasPointerCapture(e.pointerId)) handle(e)
    }
    stick.onlostpointercapture = () => {
      p.stickX = p.stickY = 0
      knob.style.transform = ''
    }
    $('jump').onpointerdown = () => {
      p.press('Space', true)
      p.press('Space', false)
    }
  }
  private drawRoutes(ctx: CanvasRenderingContext2D, size: number) {
    ctx.lineWidth = size * 1.28
    ctx.strokeStyle = '#fcd68baa'
    ctx.stroke(this.paths)
    ctx.lineWidth = size * 2.1
    ctx.strokeStyle = '#72dfffda'
    ctx.stroke(this.rivers)
  }
  get opened() {
    return !$('gameAtlas').hidden
  }
  open() {
    if (this.opened) return this.close()
    if (document.pointerLockElement) document.exitPointerLock()
    this.game.player.stop()
    $('trailUI').classList.remove('immersive')
    $('gameAtlas').hidden = false
    place('you', this.game.player)
    $('you').style.transform = 'translate(-50%,-50%) rotate(' + this.game.player.bearing + 'deg)'
    this.select(this.goal)
  }
  close() {
    $('gameAtlas').hidden = true
    this.next = 0
  }
  private select(to?: Destination) {
    this.selected = to
    $('mapTarget').hidden = !to
    for (const id of ['setTarget', 'travel']) ($(id) as HTMLButtonElement).disabled = !to
    $('setTarget').textContent = to && this.goal === to ? 'Remover destino' : 'Marcar destino'
    if (!to) {
      $('pinText').textContent = 'Escolha um lugar ou toque no mapa.'
      return
    }
    place('mapTarget', to)
    const p = this.game.player
    $('pinText').textContent = to.name + '  ·  ' + distance(Math.hypot(to.x - p.x, to.z - p.z))
  }
  update(now: number, weather: Weather) {
    const p = this.game.player,
      w = this.game.world
    $('gameTicks').style.transform = 'translateX(' + -p.bearing * 2.12 + 'px)'
    if (now < this.next) return
    this.next = now + 140
    const near = nearestPlace(p.x, p.z)
    $('localName').textContent = near.meters < 750 ? places[near.index].name : 'Yosemite'
    $('elevation').textContent = Math.round(p.y).toLocaleString('pt-BR') + ' m de altitude'
    $('mileage').textContent = p.edge ? 'Limite da área explorável' : distance(p.distance) + ' a pé'
    const goal = this.goal
    const dest = $('destination')
    dest.hidden = !goal
    if (goal) {
      const dx = goal.x - p.x,
        dz = goal.z - p.z
      const delta = Math.atan2(dx, -dz) - p.yaw
      const meters = Math.hypot(dx, dz)
      dest.innerHTML =
        '<span style="transform:rotate(' +
        delta +
        'rad)">↑</span>' +
        goal.name +
        ' · ' +
        distance(meters)
      if (meters < 7) {
        this.goal = undefined
        this.announce('Você chegou ao destino')
      }
    }
    const m = this.mini
    m.save()
    m.fillStyle = '#203634'
    m.fillRect(0, 0, 288, 288)
    m.translate(144, 144)
    m.save()
    m.scale(0.22, 0.22)
    m.translate(-p.x, -p.z)
    m.drawImage(this.game.relief, 0, 0, W, D)
    m.fillStyle = '#12202048'
    m.fillRect(p.x - 710, p.z - 710, 1420, 1420)
    this.drawRoutes(m, 8)
    if (goal) {
      m.fillStyle = '#ffdc87'
      m.beginPath()
      m.arc(goal.x, goal.z, 27, 0, 6.29)
      m.fill()
    }
    m.restore()
    m.rotate(p.yaw)
    const fan = m.createRadialGradient(0, 0, 1, 0, 0, 120)
    fan.addColorStop(0, '#ffdb8b85')
    fan.addColorStop(1, '#ffde8500')
    m.fillStyle = fan
    m.beginPath()
    m.moveTo(0, 0)
    m.arc(0, 0, 121, -2.38, -0.76)
    m.fill()
    m.fillStyle = '#fff'
    m.strokeStyle = '#2c372f'
    m.lineWidth = 4
    m.beginPath()
    m.moveTo(0, -20)
    m.lineTo(-13, 14)
    m.lineTo(0, 8)
    m.lineTo(13, 14)
    m.closePath()
    m.stroke()
    m.fill()
    m.restore()
    w.lines(p.x, p.z)
    this.audio.explore(p.y, w.bank, weather, p.x, p.z, p.yaw)
  }
}
