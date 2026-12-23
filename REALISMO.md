# Como o vale ganha vida

[Guia e controles](LEIA-ME.md) · [Vídeo de 54 segundos](https://github.com/felipelmc/yosemite-simulator/releases/download/v2.9.1/Yosemite-2.9.1.mp4) · [Código nativo](native)

As imagens desta página foram capturadas no aplicativo para macOS. Os atalhos levam ao cenário de cada cena. O enquadramento, a luz e a posição dos animais dependem de quando você chega e para onde olha.

## Um olhar mais demorado

| Clareira de El Capitan · **3** | Corvo diante do paredão |
| --- | --- |
| ![Detalhe do focinho, das orelhas e da galhada do veado](capturas/v2.9/buck.jpg) | ![Penas abertas na ponta das asas de um corvo](capturas/v2.9/raven.jpg) |

Os [três veados-mula](native/Wildlife.hpp) pastam em pontos diferentes da clareira. A [postura](capturas/v2.9/portrait.jpg) e a cauda de ponta preta se inspiram nas [referências do National Park Service](https://www.nps.gov/wica/learn/nature/mule-deer-odocoileus-hemionus.htm). Cada um escolhe onde pastar em seguida, preserva espaço para os vizinhos e reage ao alarme do grupo. Durante a fuga, sustenta a direção dos primeiros saltos. Quando o perigo se afasta, procura o grupo novamente. As orelhas e o olhar antecipam a mudança de direção do peito.

A passada muda aos poucos entre caminhada, trote e saltos. O animal freia antes das curvas e transfere o peso para as patas externas. A pata interna se solta antes que a anca ultrapasse o casco. Em suspensão, a pata descreve um arco orientado para o próximo apoio. Ao pousar, as duas metades do casco se afastam ligeiramente. Ombros e coxas compartilham com o tronco um anel de 26 pontos por perna. Os tendões acompanham a flexão até o casco.

Os dois corvos ganham altura com o alarme do grupo. Alternam batidas de asa com trechos de voo planado. Nas curvas, inclinam o corpo e encurtam o movimento da asa interna.

| Rio Merced · **2** | Pinheiral · **0** |
| --- | --- |
| ![Urso de pelagem canela na outra margem](capturas/v2.9/cinnamon.jpg) | ![Esquilo agarrado à casca do pinheiro](capturas/v2.9/climb.jpg) |

| Cascos fendidos de um veado-mula | Pata e garras de um urso-negro |
| --- | --- |
| ![Detalhe de cada metade dos cascos dianteiros](capturas/v2.9/hooves.jpg) | ![Pata dianteira do urso de pelagem canela pouco antes do apoio](capturas/v2.9/paw.jpg) |

Os [dois ursos](native/Bear.hpp) são da mesma espécie. Veja de perto o [urso de Yosemite Creek](capturas/v2.9/black-bear.jpg) e o [de pelagem canela](capturas/v2.9/cinnamon-close.jpg). As cores se inspiram nos [ursos-negros de Yosemite](https://www.nps.gov/yose/learn/nature/bears.htm). Cada um escolhe onde farejar e move o focinho de um lado para o outro. Antes de mudar de rumo, o urso estima o espaço de que precisa para frear e fazer a curva. A cabeça inicia o movimento. O corpo acompanha com passos curtos, inclusive laterais se uma pedra ou árvore bloquear a saída. Parado, o urso pode espiar por cima do ombro sem girar o corpo inteiro.

A sola se orienta pela inclinação do terreno. O cotovelo e o punho acompanham o avanço da escápula sobre a pata apoiada. A pele cobre o tronco e as pernas numa superfície contínua, com 28 pontos em cada junção. O volume junto à escápula, no antebraço e na coxa acompanha o peso sobre a pata e o alcance do passo. Os dedos se abrem levemente durante o apoio. A pata dianteira dobra cedo na saída, enquanto o calcanhar traseiro prolonga o impulso.

| Impulso do veado-mula | Corrida na margem do Merced |
| --- | --- |
| ![Veado-mula em pleno salto](capturas/v2.9/deer-run.jpg) | ![Patas do urso ao passar pela vegetação](capturas/v2.9/bear-run.jpg) |

Para controlar as dobras de pele nos veados, o simulador redistribui a deformação nos triângulos em torno das articulações, mantendo fixos os anéis nas duas pontas da perna. Nos ursos, a passada encurta nas curvas e a malha reparte a torção na axila e na virilha. Ao piscar, a pele se redistribui ao longo das pálpebras. A musculatura é uma aproximação geométrica. Manobras apertadas junto a obstáculos ainda podem causar compressões ou interseções locais.

Os [esquilos](native/Squirrels.hpp) foram inspirados no esquilo-cinzento-ocidental, um dos [mamíferos do parque](https://www.nps.gov/yose/learn/nature/mammals.htm). Entre uma mordida e outra eles param para escutar. Ao fugir, seguram a bolota com os dentes, tomam impulso com as patas traseiras e amortecem o pouso com as dianteiras. A cauda ajuda a equilibrar o corpo nas curvas. Cada refúgio tem um trajeto próprio, ajustado ao terreno. O esquilo do pinheiral salta do tronco caído e sobe pela casca. O de Vernal Fall se abriga junto à trilha.

**O** ativa o [acompanhamento pelos binóculos](native/Observation.hpp). A câmera considera direção, distância e relevo. Galhos e capim podem continuar na frente da lente. Os encontros são locais, com refúgios definidos para os esquilos e áreas de atividade para os outros animais. As formas, os pelos e a animação são gerados por código. A simulação não prevê a localização nem o comportamento dos animais reais.

### Dentro dos binóculos

| O focinho e as orelhas do urso | O esquilo de Vernal Fall |
| --- | --- |
| ![Detalhe do pelo e do focinho do urso em Yosemite Creek](capturas/v2.9/snout.jpg) | ![Patas do esquilo em torno da bolota](capturas/v2.9/creek.jpg) |

O [sistema de pelagem](native/Groom.hpp) usa a pele em repouso para distribuir as raízes. Cada tufo mantém sua posição relativa no mesmo triângulo durante a animação. A inércia do movimento e a rajada local inclinam as pontas, com resposta mais discreta nos pelos curtos. A [GPU desenha os tufos](native/Groom.metal) na direção do pelo em cada parte do corpo, com comprimentos e tons variados. A densidade varia com o tamanho aparente do animal. Fios mais finos que um pixel perdem opacidade gradualmente. A projeção usa coordenadas relativas à câmera para preservar detalhes de milímetros em um vale com dezenas de quilômetros. Uma [projeção de luz](native/AnimalLight.metal) de 1.024 × 1.024 acompanha o animal em destaque para captar sombras menores que as da paisagem. Duas projeções adicionais usam a postura de cada quadro. A vista de baixo, de 512 × 512, localiza a superfície mais baixa e controla a sombra junto ao chão. A vista de cima, de 384 × 384, estima a luz do céu que chega a áreas como a parte interna das pernas e a mandíbula. O reflexo difuso do céu acompanha a curvatura do pelo sobre os ombros.

Com **O**, a [lente](native/Optics.metal) calcula quanto desfocar cada região a partir da distância ao animal, da ampliação e da profundidade da imagem. A rolagem ajusta a ampliação durante o acompanhamento. Ao sair, a nitidez volta gradualmente ao restante da cena. Em ampliações altas, ainda pode haver cintilação nos pelos finos, compressão na parte interna das articulações e falhas nas bordas de objetos fora de foco.

## O que cresce no caminho

| Flores na clareira | Luz no pinheiral |
| --- | --- |
| ![Tremoços roxos entre hastes de capim](capturas/v2.9/lupine.jpg) | ![Fachos de luz e vegetação baixa na clareira de Tunnel View](capturas/v2.9/forest.jpg) |

O terreno de aproximadamente 27 × 19 km usa uma grade de elevação de dois metros. As 5.806.360 árvores mantêm suas posições. A [geometria das copas](native/Forest.hpp) inclui oito variações de coníferas, quatro de carvalhos e duas de árvores secas. O inverno deixa os carvalhos sem folhas. Pressione **⌥ + 4** para olhar de baixo do carvalho ou **⌥ + 0** para fazer o mesmo no pinheiral. Caminhe de lado para enxergar os espaços entre ramos em diferentes profundidades.

Até 19 m do tronco, a árvore inteira usa folhas ou agulhas individuais em 3D. Cada folha de carvalho tem pecíolo, nervura central curva e duas margens com recortes assimétricos. As nervuras menores são desenhadas pelo [material da folha](native/Park.metal). As agulhas têm seção triangular e afilam até a ponta. Os quatro modelos de carvalho somam 61.233 folhas, e os oito de pinheiro somam 645.171 agulhas. O aplicativo reutiliza essas malhas nas árvores próximas.

A distância é medida na horizontal até a base da árvore. De 19 a 32 m, a [malha da copa](native/Canopy.hpp) se simplifica gradualmente. O carvalho mantém o talo e a nervura de cada folha enquanto perde recortes finos. No pinheiro, cada trio de agulhas converge para uma agulha 3D mais larga no mesmo ponto do ramo. As duas malhas coincidem quando a GPU passa a usar menos triângulos.

A copa permanece toda em 3D até 40 m. Entre 40 e 64 m, os grupos texturizados ganham espaço e as folhas saem em momentos diferentes. O mapa de sombras, com resolução de cerca de 5,5 cm, usa grupos a partir de 15 m. A imagem da árvore inteira entra entre 88 e 141 m. O zoom alto pode revelar as transições.

Veja o carvalho [a 26 m](capturas/v2.9/oak-26m.jpg) e [a 40 m](capturas/v2.9/oak-40m.jpg), e o pinheiro [a 26 m](capturas/v2.9/pine-26m.jpg) e [a 40 m](capturas/v2.9/pine-40m.jpg). As imagens usam ampliação para mostrar a folhagem.

| Caminhada entre os pinheiros | Pedalada no mesmo bosque |
| --- | --- |
| ![Caminhada sob a copa dos pinheiros](capturas/v2.9/walk.jpg) | ![Vista da bicicleta entre os troncos](capturas/v2.9/ride.jpg) |

| Carvalho em Yosemite Creek | Pinheiro de Tunnel View |
| --- | --- |
| ![Luz atravessando as folhas do carvalho](capturas/v2.9/oak-interior.jpg) | ![Ramificações no interior da copa do pinheiro](capturas/v2.9/pine-interior.jpg) |

Ao iniciar o aplicativo, o [cálculo da luz difusa](native/Canopy.hpp) distribui a área dos galhos e da folhagem de cada modelo em uma grade de 44 × 44 × 44 células. O programa estima quanto céu fica visível em nove direções e guarda o resultado nos vértices. Essa parcela acompanha os galhos ao vento. A luz solar direta e as sombras da paisagem se atualizam durante o passeio.

A [vegetação rasteira](native/Flora.hpp) cresce em grupos. Umidade, declive, sombra e pequenas áreas escolhidas à mão influenciam a distribuição. Há tremoços, flores amarelas e vermelhas no prado, juncos e lírios junto à água, samambaias, manzanitas e flores brancas no bosque. Pequenos detalhes perdem definição entre 24 e 36 m.

Duas rochas e um tronco somam 17.200 triângulos provenientes de [escaneamentos da Poly Haven na África do Sul](SCANS.md). A camada de grão de granito nas pedras reage à umidade perto da queda.

## Do sol à hora azul

| Tunnel View | Curry Village |
| --- | --- |
| ![O vale na sombra e o topo dos paredões iluminado](capturas/v2.9/last-sun.jpg) | ![Luz das janelas de Curry Village na hora azul](capturas/v2.9/lanterns.jpg) |

Pressione **G** durante o dia. O sol leva 68 segundos até o entardecer e mais 24 até a hora azul. A sequência então se inverte. **G** também pausa o ciclo e **T** escolhe um clima. O horário é artístico.

- **Ao longe**, o [cálculo das sombras das montanhas](native/Range.metal) percorre a elevação na direção da luz numa grade de 3.072 × 3.072 amostras, a cada 11 m. A grade cobre o mapa e se atualiza quando o sol se move. A distância até a crista alarga a penumbra. Vinte e quatro amostras ao longo da linha de visão estimam quanto do ar ainda recebe sol. A mesma luz aparece nos reflexos.
- **Perto da câmera**, a [luz indireta](native/Bounce.metal) usa uma reflexão difusa em um volume de 100 × 50 × 100 m. Células de 1,25 m aproximam o formato das árvores, pedras e cabanas. A influência local diminui entre 22 e 41 m. **I** controla essa camada. A luz de janelas, o solo e a vegetação contribuem para a cor recebida pelas superfícies. Detalhes menores que a grade e reflexões sucessivas ficam de fora.

## Espere uma rajada em El Capitan

Pressione **3**, olhe um pouco para baixo e fique parado por alguns segundos. Repare primeiro no capim à sua frente e depois nas copas mais distantes. Com fones, acompanhe o som do vento conforme ele atravessa a clareira.

O capim, os galhos, as copas, a água e a névoa respondem à mesma rajada. O simulador calcula a intensidade do vento em cada ponto do terreno. As hastes dobram a partir da raiz. Cada [galho](native/TreeWind.metal) gira no ponto em que nasce e herda a inclinação do tronco. Os ramos respondem à rajada local com atrasos diferentes. Cada folha e agulha herda a rotação do ramo e tem uma oscilação própria. A base fica presa ao ponto de inserção e o deslocamento cresce em direção à ponta. O mapa de sombras acompanha cada quadro da animação, inclusive com a câmera parada.

As mudas de pinheiro cedem à passagem do visitante. Na bicicleta, o contato começa à frente do corpo. A base fica fixa e os ramos seguem a flexão do caule. A direção da dobra fica associada à raiz da muda até o fim do contato, mesmo quando o jogo atualiza a lista de plantas próximas. O capim também se afasta e volta à posição aos poucos. As pequenas áreas escuras junto às raízes são uma aproximação da luz bloqueada pelas touceiras.

## Siga a água até Vernal Fall

Comece em **6** e siga a margem em direção aos degraus. O atalho **9** chega perto das pedras molhadas. Gire devagar, escute a água e observe o brilho mudar nas faces do granito.

![Névoa e respingos perto de Vernal Fall](capturas/v2.9/spray.jpg)

A [descrição da Mist Trail pelo National Park Service](https://www.nps.gov/yose/planyourvisit/vernalnevadatrail.htm) orientou a escolha dos degraus e da névoa. O traçado e os degraus são ilustrativos. A superfície usada para caminhar é suavizada.

- A distância até a base da queda, a altura, a direção da superfície e a rajada determinam quanto cada trecho de rocha escurece. A película de água reflete o céu de forma irregular. É uma estimativa visual da umidade.
- A névoa se espalha a partir da queda. Os respingos mais próximos passam pelo campo de visão em três dimensões. De costas, você recebe menos gotas na lente. As que já estavam ali continuam escorrendo até desaparecer. **L** limpa a lente por um instante.
- Com fones, a direção da queda acompanha a rotação da cabeça. Uma segunda camada de frequências agudas cresce com a exposição aos respingos. Ambas usam uma gravação do National Park Service em Mammoth Cave. Os efeitos de água são visuais e sonoros.

## Entre em Mirror Lake

No ponto **5**, caminhe em frente até entrar na água e olhe para baixo. Pare por um instante. Os círculos se afastam do ponto de contato e se dissipam. A bicicleta também deixa um rastro na água rasa. Os eventos que produzem as ondas e os sons dos passos são os mesmos.

## Volte pelo próprio rastro em Curry Village

Em **8**, partindo de um dia claro, aperte **T** duas vezes. Caminhe ou pedale um pouco e olhe para trás. A neve guarda as marcas dos últimos doze contatos. As mais antigas perdem a definição até desaparecer. Os flocos somem atrás dos telhados e dos troncos.

O [guia de arquitetura do parque](https://www.nps.gov/yose/learn/management/upload/senseofplace.pdf) e o [estudo histórico de Camp Curry](https://www.nps.gov/parkhistory/online_books/yose/camp_curry_clr.pdf) orientaram detalhes das tendas, das janelas e dos apoios de madeira. A distribuição das construções continua aproximada.

## Testes do aplicativo 2.9.1

O [renderizador Metal](native/Renderer.hpp) compartilha vértices que têm a mesma posição, a mesma normal e as mesmas coordenadas de textura. A ordem dos triângulos permanece intacta. Para pedras, samambaias, touceiras e mudas, ele verifica se o objeto inteiro está fora do enquadramento antes de enviá-lo à GPU. A imagem refletida usa os limites da câmera espelhada. Objetos atrás do visitante ainda podem projetar sombras à frente dele.

No Apple M4 Pro, o teste sem janela usa saída de 2.560 × 1.080 e escala Ultra de 150%, equivalente a 3.840 × 1.620 pixels internos. Cada média abaixo considera 120 quadros depois de seis de aquecimento. Os dois últimos pontos usam os atalhos de observação das copas com a câmera parada. Nos outros pontos, o visitante corre em frente. A coluna ciclo inclui simulação, envio dos comandos e espera pela GPU. O tempo na tela varia com a resolução e a carga do Mac.

| Ponto | GPU em ms | Ciclo em ms |
| --- | ---: | ---: |
| Tunnel View | 11,19 | 12,73 |
| Valley View | 22,02 | 24,42 |
| El Capitan | 16,23 | 20,78 |
| Mirror Lake | 19,84 | 21,39 |
| Glacier Point | 7,43 | 8,24 |
| Mist Trail | 28,32 | 30,38 |
| Carvalho (⌥ + 4) | 9,27 | 10,29 |
| Pinheiral (⌥ + 0) | 15,82 | 17,64 |

**Observação de animais.** Em testes separados de 20 quadros por ponto com **O** ativo e saída de 1.920 × 1.080, as médias do ciclo foram 15,00 ms em Yosemite Falls, 15,70 ms em Valley View, 15,47 ms no Pinheiral, 11,31 ms em Vernal Fall e 15,91 ms em El Capitan. No último quadro de cada tomada, o número de tufos visíveis enviados para desenho variou de 85.484 a 129.195.

**Movimento.** O [teste de animação](native/Motion.hpp) renderiza 180 quadros por cena a intervalos de 1/60 s em 960 × 540. Em cada uma das duas cenas de vento, com a câmera parada, houve 180 atualizações de sombras. Para detectar solavancos periódicos, o teste calcula a variação absoluta de luminosidade entre quadros consecutivos e separa as medições em quatro grupos pela posição no ciclo. As médias variaram de 2,703 a 2,717 em 255 no carvalho e de 2,277 a 2,294 no pinheiral.

Nas outras três cenas, o teste verificou as coordenadas da pelagem em todas as poses e acompanhou os apoios do veado-mula e dos dois ursos. Em 18 poses, o programa também reconstruiu a conectividade dos triângulos da pele e verificou se uma mesma superfície alcançava o tronco e a região das quatro patas. Nenhum ponto de apoio se deslocou enquanto a mesma pata permaneceu plantada. Essa medição acompanha o ponto no terreno. A superfície da pata ainda pode se mover alguns milímetros ao tocar o chão, especialmente em mudanças rápidas de direção.

**Curvas e arrancadas.** O [teste de poses extremas](native/Extremes.hpp) inclui 1.080 poses do grupo de veados e 630 do urso de pelagem canela a 60 Hz, além de 432 poses do urso a 24 Hz. O visitante muda de lado durante a fuga e também se aproxima de bicicleta. O veado atingiu 5,73 m/s e o urso, 4,18 m/s. Em 50.516.436 pares de triângulos, nenhuma normal geométrica mudou mais de 90° de um quadro para o seguinte. Os pontos de apoio monitorados do macho e do urso ficaram fixos durante o contato.

**Compressão.** O teste mede a área de cada triângulo da pele em relação à primeira pose da cena. O limite de aprovação nesses percursos é 20% de área preservada. O menor valor entre os veados foi de 30,43%. Para o urso de pelagem canela foi de 23,69% a 60 Hz e 24,75% a 24 Hz. Essa medida detecta dobras muito acentuadas, mas não garante que a pele nunca se atravesse em outras poses.

**Continuidade.** Em 16 fronteiras entre células da paisagem, com vento e animações congelados, o maior percentual de pixels cujo canal verde variou mais de 40 em 255 foi de 1,986% ao deslocar a câmera em dois milímetros e de 0,011% mantendo a câmera fixa.

**Geometria do chão.** O teste reconstrói os triângulos das pedras, samambaias, touceiras e mudas a partir dos índices usados pelo Metal. Os 28.605 vértices na sequência de desenho usam 13.706 registros distintos, com os mesmos atributos em cada posição. O teste também verifica uma pedra no limite do enquadramento, outra que aparece no reflexo e uma terceira que está atrás da câmera e ainda pode projetar sombra.

**Aproximação das copas.** O [teste da floresta](native/ForestWalk.hpp) repete o deslocamento de dois milímetros a nove distâncias de um carvalho e de um pinheiro. O maior percentual nos dois terços superiores da imagem de 1.152 × 648 foi 1,084%. A medição inclui o deslocamento aparente dos galhos e cobre apenas os pontos testados. Com vento e colisões ativos, o visitante percorreu 64,1 m a pé e 98,8 m de bicicleta. A GPU levou em média 23,63 ms e 21,93 ms, respectivamente, com a escala de 124% e uma amostra a cada 0,2 s.

**Contato com as mudas.** Em uma passagem simulada a 9 m/s, o teste inverteu a ordem das plantas na memória ao cruzar a muda. A haste manteve o lado da inclinação, com pico de 0,476 rad a 24 Hz e 0,477 rad a 60 Hz. Nos dois casos a inclinação causada pelo contato voltou ao repouso.

**Luz distante.** Em Glacier Point, o sol avançou por 120 intervalos de 1/30 s. O teste em 1.280 × 720 mediu as linhas 190 a 569 da imagem. O pico de pixels com variação superior a 40 em 255 no canal vermelho foi de 0,0049%. A GPU levou em média 8,94 ms por quadro nessa cena.

**Interação.** Os testes verificam cinco enquadramentos sem deslocar o visitante, a reação dos dois ursos, a fuga e o retorno dos dois esquilos e a subida no pinheiro. Também exercitam os dois atalhos para observar as copas, a bicicleta, o mapa, o áudio, os passos na água e uma caminhada de 66,5 m até a base de Vernal Fall.

### Reproduzir os testes

Depois de [compilar o aplicativo](README.md#build-from-source), execute na raiz do projeto

```sh
out="$(mktemp -d)"
game=./Yosemite.app/Contents/MacOS/Yosemite
for mode in extremes forest wildlife sierra test living elements render
do
  "$game" --"$mode" "$out" || break
done
"$game" --motion
"$game" --continuity
"$game" --benchmark-ultra
open "$out"
```

O comando `--benchmark-ultra` mede o desempenho a 150% sem alterar as preferências do aplicativo. Use `--benchmark` para medir com a escala padrão de 124%.

Para gravar o vídeo, execute `./scripts/weather-reel.sh --motion` com Node.js e FFmpeg com drawtext e libx264 instalados. O aplicativo avança a simulação em passos de 1/60 s e renderiza nove cenas em 1.920 × 1.080. Os 60 fps do arquivo indicam a cadência do vídeo. As medições de desempenho do jogo estão na seção de testes acima. A mixagem estéreo usa o vento, a orientação, a proximidade da água, os passos e a velocidade da bicicleta registrados em cada quadro.

Com o vídeo gravado, execute `./scripts/motion-study.sh` para gerar o [estudo de movimento de 24 segundos](https://github.com/felipelmc/yosemite-simulator/releases/download/v2.9.1/Yosemite-2.9.1-details.mp4). O corte mostra cinco trechos ampliados sem áudio. Exibe cada quadro original por 1/30 s, em meia velocidade, sem interpolação.

Para gerar o [corte de 30 segundos](https://github.com/felipelmc/yosemite-simulator/releases/download/v2.9.1/Yosemite-2.9.1-short.mp4), execute `./scripts/short-film.sh`. O script grava as cenas sem legendas, combina dez planos e faz a transição do som ambiente entre eles. A exportação em duas passagens gera um MP4 em 720p a 30 fps com áudio estéreo. Para criar a prévia animada do GitHub a partir desse arquivo, execute `./scripts/film-preview.sh` com um FFmpeg que inclua o codificador `libwebp_anim`.

### Referências de criação

O artigo da equipe de [The Vanishing of Ethan Carter](https://www.theastronauts.com/2014/03/visual-revolution-vanishing-ethan-carter/) discute escala e repetição de materiais fotográficos. [theHunter: Call of the Wild](https://callofthewild.thehunter.com/en) serviu de referência para a relação entre vento, som e exploração.
