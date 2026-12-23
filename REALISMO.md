# Como o vale ganha vida

[Guia e controles](LEIA-ME.md) · [Vídeo de 54 segundos](https://github.com/felipelmc/yosemite-simulator/releases/download/v2.7.0/Yosemite-2.7.mp4) · [Código nativo](native)

As imagens desta página foram capturadas no aplicativo para macOS. Os atalhos levam ao cenário de cada cena. O enquadramento, a luz e a posição dos animais dependem de quando você chega e para onde olha.

## Um olhar mais demorado

| Clareira de El Capitan · **3** | Corvo diante do paredão |
| --- | --- |
| ![Detalhe do focinho, das orelhas e da galhada do veado](capturas/v2.7/buck.jpg) | ![Penas abertas na ponta das asas de um corvo](capturas/v2.7/raven.jpg) |

Os [três veados-mula](native/Wildlife.hpp) alternam entre pastar, observar e fugir. A [postura](capturas/v2.7/portrait.jpg) e a cauda de ponta preta se inspiram nas [referências do National Park Service](https://www.nps.gov/wica/learn/nature/mule-deer-odocoileus-hemionus.htm). Escolhem a direção levando em conta o terreno, os obstáculos, o grupo e a velocidade do visitante. A posição de cada casco fica fixa no terreno durante o apoio. O joelho e o jarrete se dobram em função da distância à anca. Os cascos têm duas metades que se afastam ligeiramente ao sustentar o peso. Ombros e coxas compartilham com o tronco um anel de 26 pontos por perna. Os tendões acompanham a flexão até o casco. A passada, a inclinação do corpo e a altura do peito variam entre caminhada e fuga. A mandíbula, as pálpebras e cada orelha têm movimentos próprios. Os dois corvos seguem arcos de voo e ganham altura com o alarme do grupo. O pulso dobra e as penas externas se abrem durante a batida das asas.

| Rio Merced · **2** | Pinheiral · **0** |
| --- | --- |
| ![Urso de pelagem canela na outra margem](capturas/v2.7/cinnamon.jpg) | ![Esquilo agarrado à casca do pinheiro](capturas/v2.7/climb.jpg) |

| Cascos fendidos de um veado-mula | Pata e garras de um urso-negro |
| --- | --- |
| ![Detalhe de cada metade dos cascos dianteiros](capturas/v2.7/hooves.jpg) | ![Pata dianteira do urso de pelagem canela pouco antes do apoio](capturas/v2.7/paw.jpg) |

Os [dois ursos](native/Bear.hpp) são da mesma espécie. Veja de perto o [urso de Yosemite Creek](capturas/v2.7/black-bear.jpg) e o [de pelagem canela](capturas/v2.7/cinnamon-close.jpg). As cores se inspiram nos [ursos-negros de Yosemite](https://www.nps.gov/yose/learn/nature/bears.htm). Cada um escolhe onde farejar, apoia as patas no terreno e pode se afastar do visitante. A sola se orienta pela inclinação local do solo. O cotovelo e o punho acompanham o avanço da escápula sobre a pata apoiada. A pele cobre o tronco e as quatro pernas numa superfície contínua. Cada junção usa um anel de 28 pontos. As mudanças de volume junto à escápula, no antebraço e na coxa acompanham o peso sobre a pata e o alcance do passo. Os dedos se abrem levemente durante o apoio. A musculatura é uma aproximação geométrica. Em uma corrida com as pernas muito estendidas ainda pode haver dobras na face interna da coxa. A área das árvores e pedras que restringe a caminhada do urso independe da câmera.

Os [esquilos](native/Squirrels.hpp) foram inspirados no esquilo-cinzento-ocidental, um dos [mamíferos do parque](https://www.nps.gov/yose/learn/nature/mammals.htm). O do pinheiral parte de um ponto sobre a malha escaneada do tronco. Ele salta pelo capim, acompanha a inclinação e a espessura do pinheiro e espera na casca. O de Vernal Fall se abriga junto à trilha.

**O** ativa o [acompanhamento pelos binóculos](native/Observation.hpp). A câmera considera direção, distância e relevo. Galhos e capim podem continuar na frente da lente. Os encontros são locais, com refúgios definidos para os esquilos e áreas de atividade para os outros animais. As formas, os pelos e a animação são gerados por código. A simulação não prevê a localização nem o comportamento dos animais reais.

### Dentro dos binóculos

| O focinho e as orelhas do urso | O esquilo de Vernal Fall |
| --- | --- |
| ![Detalhe do pelo e do focinho do urso em Yosemite Creek](capturas/v2.7/snout.jpg) | ![Patas do esquilo em torno da bolota](capturas/v2.7/creek.jpg) |

O [sistema de pelagem](native/Groom.hpp) usa a pele em repouso para distribuir as raízes. Cada tufo mantém sua posição relativa no mesmo triângulo durante a animação. A inércia do movimento e a rajada local inclinam as pontas, com resposta mais discreta nos pelos curtos. A [GPU desenha os tufos](native/Groom.metal) na direção do pelo em cada parte do corpo, com comprimentos e tons variados. A densidade varia com o tamanho aparente do animal. Fios mais finos que um pixel perdem opacidade gradualmente. A projeção usa coordenadas relativas à câmera para preservar detalhes de milímetros em um vale com dezenas de quilômetros. Uma [projeção de luz](native/AnimalLight.metal) de 1.024 × 1.024 acompanha o animal em destaque para captar sombras menores que as da paisagem. Duas projeções adicionais usam a postura de cada quadro. A vista de baixo, de 512 × 512, localiza a superfície mais baixa e controla a sombra junto ao chão. A vista de cima, de 384 × 384, estima a luz do céu que chega a áreas como a parte interna das pernas e a mandíbula. O reflexo difuso do céu acompanha a curvatura do pelo sobre os ombros.

Com **O**, a [lente](native/Optics.metal) calcula quanto desfocar cada região a partir da distância ao animal, da ampliação e da profundidade da imagem. A rolagem ajusta a ampliação durante o acompanhamento. Ao sair, a nitidez volta gradualmente ao restante da cena. Em ampliações altas, ainda pode haver cintilação nos pelos finos, compressão na parte interna das articulações e falhas nas bordas de objetos fora de foco.

## O que cresce no caminho

| Flores na clareira | Luz no pinheiral |
| --- | --- |
| ![Tremoços roxos entre hastes de capim](capturas/v2.7/lupine.jpg) | ![Fachos de luz e vegetação baixa na clareira de Tunnel View](capturas/v2.7/forest.jpg) |

O terreno de aproximadamente 27 × 19 km usa uma grade de elevação de dois metros. As 5.806.360 árvores mantêm suas posições. A [geometria das copas](native/Forest.hpp) inclui oito variações de coníferas, quatro de carvalhos e duas de árvores secas. O inverno deixa os carvalhos sem folhas. A curta distância aparecem ramos laterais, folhas dobradas e agulhas em torno dos brotos. Os grupos maiores de folhas e agulhas desaparecem gradualmente na aproximação entre 29 e 16 m. Alguns grupos menores ainda usam superfícies texturizadas. Imagens substituem gradualmente as copas entre cerca de 88 e 141 m. A transição pode ficar visível com zoom alto.

| Carvalho em Yosemite Creek | Pinheiro de Tunnel View |
| --- | --- |
| ![Luz atravessando as folhas do carvalho](capturas/v2.7/oak-interior.jpg) | ![Ramificações no interior da copa do pinheiro](capturas/v2.7/pine-interior.jpg) |

Ao iniciar o aplicativo, o [cálculo da luz difusa](native/Canopy.hpp) distribui a área dos galhos e da folhagem de cada modelo em uma grade de 44 × 44 × 44 células. O programa estima quanto céu fica visível em nove direções e guarda o resultado nos vértices. Essa parcela acompanha os galhos ao vento. A luz solar direta e as sombras da paisagem se atualizam durante o passeio.

A [vegetação rasteira](native/Flora.hpp) cresce em grupos. Umidade, declive, sombra e pequenas áreas escolhidas à mão influenciam a distribuição. Há tremoços, flores amarelas e vermelhas no prado, juncos e lírios junto à água, samambaias, manzanitas e flores brancas no bosque. Pequenos detalhes perdem definição entre 24 e 36 m.

Duas rochas e um tronco somam 17.200 triângulos provenientes de [escaneamentos da Poly Haven na África do Sul](SCANS.md). A camada de grão de granito nas pedras reage à umidade perto da queda.

## Do sol à hora azul

| Tunnel View | Curry Village |
| --- | --- |
| ![O vale na sombra e o topo dos paredões iluminado](capturas/v2.7/last-sun.jpg) | ![Luz das janelas de Curry Village na hora azul](capturas/v2.7/lanterns.jpg) |

Pressione **G** durante o dia. O sol leva 68 segundos até o entardecer e mais 24 até a hora azul. A sequência então se inverte. **G** também pausa o ciclo e **T** escolhe um clima. O horário é artístico.

- **Ao longe**, o [cálculo das sombras das montanhas](native/Range.metal) percorre a elevação na direção da luz numa grade de 3.072 × 3.072 amostras, a cada 11 m. A grade cobre o mapa e se atualiza quando o sol se move. A distância até a crista alarga a penumbra. Vinte e quatro amostras ao longo da linha de visão estimam quanto do ar ainda recebe sol. A mesma luz aparece nos reflexos.
- **Perto da câmera**, a [luz indireta](native/Bounce.metal) usa uma reflexão difusa em um volume de 100 × 50 × 100 m. Células de 1,25 m aproximam o formato das árvores, pedras e cabanas. A influência local diminui entre 22 e 41 m. **I** controla essa camada. A luz de janelas, o solo e a vegetação contribuem para a cor recebida pelas superfícies. Detalhes menores que a grade e reflexões sucessivas ficam de fora.

## Espere uma rajada em El Capitan

Pressione **3**, olhe um pouco para baixo e fique parado por alguns segundos. Repare primeiro no capim à sua frente e depois nas copas mais distantes. Com fones, acompanhe o som do vento conforme ele atravessa a clareira.

O capim, os galhos, as copas, a água e a névoa respondem à mesma rajada. O simulador calcula a intensidade do vento em cada ponto do terreno. As hastes dobram a partir da raiz. Cada [galho](native/TreeWind.metal) gira no ponto em que nasce e herda a inclinação do tronco. Os ramos respondem à rajada local com atrasos diferentes. No carvalho, as folhas das pontas dobram a partir do pecíolo. Nos pinheiros, os dois lados de cada ramo se curvam em torno do eixo central. O interior das copas ainda usa grupos de folhas texturizados. O mapa de sombras acompanha cada quadro da animação, inclusive com a câmera parada.

A passagem a pé ou de bicicleta também afasta as plantas. O capim volta à posição aos poucos. As pequenas áreas escuras junto às raízes são uma aproximação da luz bloqueada pelas touceiras.

## Siga a água até Vernal Fall

Comece em **6** e siga a margem em direção aos degraus. O atalho **9** chega perto das pedras molhadas. Gire devagar, escute a água e observe o brilho mudar nas faces do granito.

![Névoa e respingos perto de Vernal Fall](capturas/v2.7/spray.jpg)

A [descrição da Mist Trail pelo National Park Service](https://www.nps.gov/yose/planyourvisit/vernalnevadatrail.htm) orientou a escolha dos degraus e da névoa. O traçado e os degraus são ilustrativos. A superfície usada para caminhar é suavizada.

- A distância até a base da queda, a altura, a direção da superfície e a rajada determinam quanto cada trecho de rocha escurece. A película de água reflete o céu de forma irregular. É uma estimativa visual da umidade.
- A névoa se espalha a partir da queda. Os respingos mais próximos passam pelo campo de visão em três dimensões. De costas, você recebe menos gotas na lente. As que já estavam ali continuam escorrendo até desaparecer. **L** limpa a lente por um instante.
- Com fones, a direção da queda acompanha a rotação da cabeça. Uma segunda camada de frequências agudas cresce com a exposição aos respingos. Ambas usam uma gravação do National Park Service em Mammoth Cave. Os efeitos de água são visuais e sonoros.

## Entre em Mirror Lake

No ponto **5**, caminhe em frente até entrar na água e olhe para baixo. Pare por um instante. Os círculos se afastam do ponto de contato e se dissipam. A bicicleta também deixa um rastro na água rasa. Os eventos que produzem as ondas e os sons dos passos são os mesmos.

## Volte pelo próprio rastro em Curry Village

Em **8**, partindo de um dia claro, aperte **T** duas vezes. Caminhe ou pedale um pouco e olhe para trás. A neve guarda as marcas dos últimos doze contatos. As mais antigas perdem a definição até desaparecer. Os flocos somem atrás dos telhados e dos troncos.

O [guia de arquitetura do parque](https://www.nps.gov/yose/learn/management/upload/senseofplace.pdf) e o [estudo histórico de Camp Curry](https://www.nps.gov/parkhistory/online_books/yose/camp_curry_clr.pdf) orientaram detalhes das tendas, das janelas e dos apoios de madeira. A distribuição das construções continua aproximada.

## Testes do aplicativo 2.7

No Apple M4 Pro, o teste sem janela usa saída de 2.560 × 1.080 e escala de renderização de 124%. Cada média abaixo considera 120 quadros depois de seis de aquecimento. A coluna ciclo inclui simulação, envio dos comandos e espera pela GPU. O tempo na tela varia com a resolução e a carga do Mac.

| Ponto | GPU em ms | Ciclo em ms |
| --- | ---: | ---: |
| Tunnel View | 13,27 | 15,04 |
| Valley View | 22,83 | 25,30 |
| El Capitan | 17,17 | 21,77 |
| Mirror Lake | 22,76 | 24,90 |
| Glacier Point | 7,93 | 9,27 |
| Mist Trail | 27,33 | 29,58 |

**Observação de animais.** Em testes separados de 20 quadros por ponto com **O** ativo e saída de 1.920 × 1.080, as médias do ciclo foram 22,78 ms em Yosemite Falls, 20,03 ms em Valley View, 15,97 ms no Pinheiral, 15,28 ms em Vernal Fall e 18,96 ms em El Capitan. No último quadro de cada tomada, o número de tufos visíveis enviados para desenho variou de 85.839 a 132.537.

**Movimento.** O [teste de animação](native/Motion.hpp) renderiza 180 quadros por cena a intervalos de 1/60 s em 960 × 540. Em cada uma das duas cenas de vento, com a câmera parada, houve 180 atualizações de sombras. Para detectar solavancos periódicos, o teste calcula a variação absoluta de luminosidade entre quadros consecutivos e separa as medições em quatro grupos pela posição no ciclo. As médias variaram de 2,289 a 2,308 em 255 no carvalho e de 1,072 a 1,080 no pinheiral.

Nas outras três cenas, o teste verificou as coordenadas da pelagem em todas as poses e acompanhou os apoios do veado-mula e dos dois ursos. Em 18 poses, o programa também reconstruiu a conectividade dos triângulos da pele e verificou se uma mesma superfície alcançava o tronco e a região das quatro patas. Nenhum ponto de apoio se deslocou enquanto a mesma pata permaneceu plantada. Essa medição acompanha o ponto no terreno. A superfície da pata ainda pode se mover alguns milímetros ao tocar o chão, especialmente em mudanças rápidas de direção.

**Continuidade.** Em 16 fronteiras entre células da paisagem, com vento e animações congelados, o maior percentual de pixels cujo canal verde variou mais de 40 em 255 foi de 1,982% ao deslocar a câmera em dois milímetros e de 0,012% mantendo a câmera fixa. A medição cobre apenas os pontos testados.

**Luz distante.** Em Glacier Point, o sol avançou por 120 intervalos de 1/30 s. O teste em 1.280 × 720 mediu as linhas 190 a 569 da imagem. O pico de pixels com variação superior a 40 em 255 no canal vermelho foi de 0,0023%. A GPU levou em média 9,05 ms por quadro nessa cena.

**Interação.** Os testes verificam cinco enquadramentos sem deslocar o visitante, a reação dos dois ursos, a fuga e o retorno dos dois esquilos e a subida no pinheiro. Também exercitam a bicicleta, o mapa, o áudio, os passos na água e uma caminhada de 66,5 m até a base de Vernal Fall.

### Reproduzir os testes

Depois de [compilar o aplicativo](README.md#build-from-source), execute na raiz do projeto

```sh
out="$(mktemp -d)"
game=./Yosemite.app/Contents/MacOS/Yosemite
for mode in wildlife sierra test living elements render
do
  "$game" --"$mode" "$out" || break
done
"$game" --motion
"$game" --continuity
"$game" --benchmark
open "$out"
```

Para gravar o vídeo, execute `./scripts/weather-reel.sh --motion` com Node.js e FFmpeg com drawtext e libx264 instalados. O aplicativo renderiza nove cenas a 60 quadros por segundo em 1.920 × 1.080. A mixagem estéreo usa o vento, a orientação, a proximidade da água e os passos registrados em cada quadro.

Com o vídeo gravado, execute `./scripts/motion-study.sh` para gerar o [estudo de movimento de 24 segundos](https://github.com/felipelmc/yosemite-simulator/releases/download/v2.7.0/Yosemite-2.7-details.mp4). O corte mostra cinco trechos ampliados sem áudio. Exibe cada quadro original por 1/30 s, em meia velocidade, sem interpolação.

### Referências de criação

O artigo da equipe de [The Vanishing of Ethan Carter](https://www.theastronauts.com/2014/03/visual-revolution-vanishing-ethan-carter/) discute escala e repetição de materiais fotográficos. [theHunter: Call of the Wild](https://callofthewild.thehunter.com/en) serviu de referência para a relação entre vento, som e exploração.
