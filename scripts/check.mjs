import { chromium } from 'playwright-core'
import { pathToFileURL } from 'node:url'
import { strict as assert } from 'node:assert'

const browser = await chromium.launch({ channel: 'chrome', args: ['--enable-unsafe-swiftshader'] })
try {
  const page = await browser.newPage({ offline: true, viewport: { width: 1280, height: 800 } })
  const errors = []
  page.on('pageerror', (error) => errors.push(error.message))
  page.on('console', (msg) => {
    if (msg.type() === 'error') errors.push(msg.text().slice(0, 350))
  })
  page.on('requestfailed', (r) => errors.push('Falha ao ler ' + r.url().slice(0, 120)))
  page.setDefaultTimeout(16000)
  const click = (id) => page.locator('#' + id).click()
  const wait = (selector) => page.locator(selector).first().waitFor({ state: 'visible' })
  const key = (k) => page.keyboard.press(k)
  await page.goto(pathToFileURL('Yosemite.html').href)
  await wait('#points .mark')
  assert.equal(await page.locator('#world').isVisible(), true, 'WebGL indisponível')
  assert.equal(await page.locator('#film button').count(), 7)
  await click('plus')
  await click('reset')
  await click('sound')
  assert.equal(await page.getAttribute('#sound', 'aria-pressed'), 'true')
  for (const mode of ['dusk', 'snow', 'sun']) {
    await click('weather')
    await click('w-' + mode)
    await page.waitForFunction(
      (mode) =>
        document.querySelector('#backdrop').src.includes('blob:') &&
        document.querySelector('#weather').textContent === mode,
      { sun: 'Dia claro', snow: 'Nevando', dusk: 'Entardecer' }[mode],
    )
  }
  for (let i = 1; i <= 7; i++) {
    await click('next')
    await wait('#film button[aria-current="true"]:nth-child(' + ((i % 7) + 1) + ')')
    assert.equal(await page.locator('#backdrop').evaluate((img) => img.naturalWidth > 3000), true)
  }
  console.log('Sete vistas e três condições de luz e clima disponíveis offline.')
  await page.locator('.mark').first().click()
  await click('goto')
  await wait('#name:text-is("El Capitan")')
  await click('details')
  const download = page.waitForEvent('download')
  await click('photo')
  assert.match((await download).suggestedFilename(), /El Capitan.jpg/)
  await key('p')
  await click('pause')
  await click('skip')
  await wait('#name:text-is("Yosemite Falls")')
  await click('end')
  await click('hide')
  await key('h')
  await click('walk')
  await wait('#park.hiking')
  assert.equal(await page.textContent('#localName'), 'Yosemite Falls')
  const heading = () => page.locator('#gameTicks').evaluate((el) => el.style.transform)
  const initial = await heading()
  await page.mouse.move(550, 430)
  await page.mouse.down()
  await page.mouse.move(740, 340, { steps: 8 })
  await page.mouse.up()
  await page.waitForTimeout(200)
  assert.notEqual(initial, await heading(), 'A câmera deve acompanhar o arrasto')
  await page.keyboard.down('d')
  await page.waitForFunction(() => parseInt(document.querySelector('#mileage').textContent) >= 1)
  await page.keyboard.up('d')
  await key('Space')
  await key('b')
  assert.equal(await page.getAttribute('#lens', 'aria-pressed'), 'true')
  const shot = page.waitForEvent('download')
  await key('c')
  assert.match((await shot).suggestedFilename(), /Yosemite Falls.*\.jpg$/)
  await key('h')
  assert.equal(await page.locator('#trailUI.immersive').count(), 1)
  await key('h')
  await click('gameWeather')
  assert.equal(await page.getAttribute('#park', 'data-weather'), 'dusk')
  await key('t')
  await wait('#flakes')
  await key('t')
  await key('m')
  await wait('#gameAtlas')
  await page.locator('#atlasImage').click({ position: { x: 90, y: 96 } })
  await click('setTarget')
  await wait('#destination')
  await click('radar')
  await click('travel')
  await wait('#localName:text-is("Yosemite")')
  await key('m')
  await click('stop-0')
  await click('travel')
  await wait('#localName:text-is("Tunnel View")')
  await page.keyboard.down('Shift')
  await page.keyboard.down('w')
  await page.waitForFunction(
    () => parseInt(document.querySelector('#mileage').textContent) >= 65,
    null,
    { timeout: 30000 },
  )
  await page.keyboard.up('w')
  await page.keyboard.up('Shift')
  console.log(
    'Câmera, movimento lateral, viagem rápida, fotografia e corrida livre de mais de 65 m verificados.',
  )
  await click('walkClose')
  await wait('#park:not(.hiking)')
  console.log('Exploração, passeio, som e cartão-postal disponíveis.')
  await page.setViewportSize({ width: 390, height: 840 })
  await click('map')
  await wait('#park.mapping')
  assert.equal(await page.locator('#pins button:visible').count(), 7)
  await click('fly')
  await wait('#park.flying')
  await page.waitForTimeout(2000)
  await click('mapReset')
  await page.locator('.pin').last().click()
  await wait('#name:text-is("Glacier Point")')
  await click('settings')
  await click('credits')
  await wait('#panel.credits a')
  const touch = await browser.newPage({
    offline: true,
    hasTouch: true,
    isMobile: true,
    viewport: { width: 390, height: 844 },
  })
  touch.on('pageerror', (e) => errors.push(e.message))
  await touch.goto(pathToFileURL('Yosemite.html').href)
  await touch.locator('#points .mark').first().waitFor({ state: 'attached' })
  await touch.locator('#walk').tap()
  await touch.locator('#stick').waitFor({ state: 'visible' })
  const { x, y } = await touch.locator('#stick').boundingBox()
  const cdp = await touch.context().newCDPSession(touch)
  await cdp.send('Input.dispatchTouchEvent', {
    type: 'touchStart',
    touchPoints: [{ x: x + 56, y: y + 13 }],
  })
  await touch.waitForFunction(() => parseInt(document.querySelector('#mileage').textContent) >= 2)
  await cdp.send('Input.dispatchTouchEvent', { type: 'touchEnd', touchPoints: [] })
  await touch.locator('#jump').tap()
  await touch.locator('#gameMap').tap()
  await touch.locator('#stop-4').tap()
  await touch.locator('#travel').tap()
  await touch.locator('#localName:text-is("Mirror Lake")').waitFor()
  await touch.close()
  assert.deepEqual(errors, [])
  console.log('Mapa, voo, navegação em tela estreita e créditos verificados. Nenhum erro de navegador.')
} finally {
  await browser.close()
}
