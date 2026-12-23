# O que observar ao caminhar pelo vale

[Comparar oito vistas na versão 2.2 e na 2.3](https://github.com/felipelmc/yosemite-simulator/releases/download/v2.3.0/Yosemite-2.3.html) · [Ver Luz no vale em 36 segundos](https://github.com/felipelmc/yosemite-simulator/releases/download/v2.3.0/Yosemite-2.3.mp4) · [Vídeo da versão 2.2](https://github.com/felipelmc/yosemite-simulator/releases/download/v2.2.0/Yosemite-2.2.mp4) · [Controles do aplicativo](LEIA-ME.md)

## Revisão visual da versão 2.3

Para comparar as cenas, executei a mesma sequência de capturas nos dois aplicativos. O [comparador](https://github.com/felipelmc/yosemite-simulator/releases/download/v2.3.0/Yosemite-2.3.html) contém os arquivos JPEG originais. Baixe o HTML e abra no navegador. A divisória muda apenas a porção visível de cada imagem.

[![Comparador com a versão 2.2 à esquerda e a 2.3 à direita](capturas/v2.3/comparacao.jpg)](https://github.com/felipelmc/yosemite-simulator/releases/download/v2.3.0/Yosemite-2.3.html)

| O que chamava a atenção nas imagens | O que mudou |
| --- | --- |
| Riscos pretos no meio dos troncos | A imagem usada nas árvores distantes incluía um segundo tronco. Agora a faixa central desaparece gradualmente onde a casca já tem volume. |
| Árvores muito parecidas e margens quase vazias | A inclinação varia entre árvores. Parte dos galhos continua visível até 96 m. Os arbustos se distribuem em manchas conforme o solo, a proximidade da água e a sombra. |
| Reflexo claro nas bordas do rio | A câmera de reflexo inclui uma margem adicional para a distorção das ondas. |
| Uma cortina triangular em Vernal Fall | A água parte de trechos diferentes da borda. A altura da queda controla o tempo de voo, e a corrente carrega a espuma. O paredão ganhou blocos de granito e fendas. |
| Construções repetidas, janelas chapadas e uma estrada uniforme | Há diferenças nos alpendres, nos painéis de madeira e nas cortinas. Na estrada, o solo está mais gasto na faixa de passagem e há pedrinhas nas bordas. |
| Objetos que pareciam flutuar | A profundidade da imagem ajuda a estimar quanto as superfícies escondem a luz umas das outras. Isso escurece os pontos de contato entre pedras, plantas e chão. |

![Troncos e sub-bosque](capturas/v2.3/woods.jpg)

**O que continua aproximado.** As árvores à distância usam imagens sobre planos. A vegetação fina pode cintilar na caminhada. As fendas, os blocos e os degraus foram modelados para a cena. A água usa superfícies animadas e partículas. As cortinas simulam profundidade, e os chalés continuam sem interiores exploráveis.

## Espere uma rajada em El Capitan

Pressione **3**, olhe um pouco para baixo e fique parado por alguns segundos. Repare primeiro no capim à sua frente e depois nas copas mais distantes. Com fones, acompanhe o som do vento conforme ele atravessa a clareira.

![Sementes de capim entre as touceiras de El Capitan](capturas/v2.2/meadow.jpg)

Na versão 2.2, o capim, os galhos, as copas, a água e a névoa respondem à mesma rajada. O simulador calcula a intensidade do vento em cada ponto do terreno. As hastes dobram a partir da raiz. A copa responde com atraso e os galhos acompanham a árvore à qual pertencem. O mapa de sombras se atualiza mesmo quando a pessoa está parada.

A passagem a pé ou de bicicleta também afasta as plantas. O capim volta à posição aos poucos. As pequenas áreas escuras junto às raízes são uma aproximação da luz bloqueada pelas touceiras.

![Luz entre os pinheiros](capturas/v2.2/sun.jpg)

## Siga a água até Vernal Fall

Comece em **6** e siga a margem em direção aos degraus. O atalho **9** chega perto das pedras molhadas. Gire devagar, escute a água e observe o brilho mudar nas faces do granito.

![Névoa e gotas na base de Vernal Fall](capturas/v2.2/spray.jpg)

A [descrição da Mist Trail pelo National Park Service](https://www.nps.gov/yose/planyourvisit/vernalnevadatrail.htm) orientou a escolha dos degraus e da névoa. O traçado e os degraus são ilustrativos. A superfície usada para caminhar é suavizada.

- A distância até a base da queda, a altura, a direção da superfície e a rajada determinam quanto cada trecho de rocha escurece. A película de água reflete o céu de forma irregular. É uma estimativa visual da umidade.
- A névoa se espalha a partir da queda. Os respingos mais próximos passam pelo campo de visão em três dimensões. De costas, você recebe menos gotas na lente. As que já estavam ali continuam escorrendo até desaparecer. **L** limpa a lente por um instante.
- Com fones, a direção da queda acompanha a rotação da cabeça. Uma segunda camada de frequências agudas cresce com a exposição aos respingos. Ambas usam uma gravação do National Park Service em Mammoth Cave. Os efeitos de água são visuais e sonoros.

## Entre em Mirror Lake

No ponto **5**, caminhe em frente até entrar na água e olhe para baixo. Pare por um instante. Os círculos se afastam do ponto de contato e se dissipam. A bicicleta também deixa um rastro na água rasa. Os eventos que produzem as ondas e os sons dos passos são os mesmos.

![Ondas dos passos em Mirror Lake](capturas/v2.2/ripples.jpg)

## Volte pelo próprio rastro em Curry Village

Em **8**, partindo de um dia claro, aperte **T** duas vezes. Caminhe ou pedale um pouco e olhe para trás. A neve guarda as marcas dos últimos doze contatos. As mais antigas perdem a definição até desaparecer. Os flocos somem atrás dos telhados e dos troncos.

![Neve entre as cabanas](capturas/v2.2/snow.jpg)

O [guia de arquitetura do parque](https://www.nps.gov/yose/learn/management/upload/senseofplace.pdf) e o [estudo histórico de Camp Curry](https://www.nps.gov/parkhistory/online_books/yose/camp_curry_clr.pdf) orientaram detalhes das tendas, das janelas e dos apoios de madeira. A distribuição das construções continua aproximada.

## Continuidade e desempenho

A posição e o tamanho das pedras determinam sua malha. Os detalhes do chão se sobrepõem nas bordas das regiões do cenário. Cada touceira conserva a mesma posição, e a grade de sombras acompanha o mundo em incrementos de um texel. A vegetação distante usa menos geometria. Algumas transições ainda podem ser visíveis em encostas abertas ou com os binóculos.

O teste `--continuity` compara pares de imagens de 1280 × 720 em 16 limites de região, com tempo e vento congelados. A medida é a maior porcentagem de pixels cuja variação no canal verde passa de 40 em 255 níveis.

| Diferença máxima | 2.2 | 2.3 |
| --- | ---: | ---: |
| A câmera se desloca 2 mm ao cruzar a borda | 1,111% | 1,962% |
| A região muda e a câmera fica exatamente no mesmo lugar | 0,002% | 0,003% |

O primeiro ensaio inclui o deslocamento aparente dos detalhes muito próximos. O segundo isola as mudanças na montagem do cenário. A maior diferença em movimento ocorreu na encosta, com um arbusto muito perto da câmera. O ajuste no contraste das bordas reduziu essa medição de 2,014% para 1,962%. Os limites de 2% em movimento e 0,5% com a câmera parada foram mantidos. Nenhum dos ensaios mede a fluidez do jogo inteiro.

O teste `--benchmark` mede o tempo médio de GPU por quadro, após aquecimento, durante 120 quadros de cada cena. A execução local usou um Apple M4 Pro, com saída de 2560 × 1080 fora da tela e escala interna de 124%.

| Cena | GPU na 2.2 | GPU na 2.3 |
| --- | ---: | ---: |
| Tunnel View | 9,38 ms | 9,27 ms |
| Valley View | 17,78 ms | 17,47 ms |
| El Capitan | 9,95 ms | 10,04 ms |
| Mirror Lake | 17,39 ms | 17,20 ms |
| Glacier Point | 6,10 ms | 5,80 ms |
| Mist Trail | 20,70 ms | 23,37 ms |

A maior diferença de custo foi na Mist Trail, cerca de 13% a mais por quadro. As pequenas diferenças nas demais cenas podem variar entre execuções. A água exige uma segunda vista para os reflexos. A taxa de quadros durante o jogo também depende da CPU, da resolução da janela e da tela. Se preferir mais fluidez perto da água, selecione **Nativa** nos ajustes.

O teste `--elements` verifica o vento, a exposição aos respingos de frente e de costas, a opção de desligar as gotas e a entrada na água rasa. Salva imagens para conferir os efeitos de perto. [Comandos para repetir os testes](LEIA-ME.md#compilação-e-verificação).

## Referências e próximos experimentos

A equipe de [The Vanishing of Ethan Carter](https://www.theastronauts.com/2014/03/visual-revolution-vanishing-ethan-carter/) discutiu a escala e a repetição de materiais fotográficos. [theHunter: Call of the Wild](https://callofthewild.thehunter.com/en) serviu de referência para observar a relação entre vento, som e exploração.

Um próximo teste seria comparar fotografias de três trechos de cinco metros do vale com as mesmas vistas no simulador. O tamanho das folhas, a textura do granito e a distância entre as raízes ajudariam a calibrar o chão. Outra melhoria seria medir quanto tempo o granito demora para secar depois de uma rajada e simular essa variação ao longo do tempo.
