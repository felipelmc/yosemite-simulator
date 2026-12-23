# Yosemite Simulator · Edição para navegador

Visita virtual em português, feita com TypeScript e Three.js. Abra **Yosemite.html** no Chrome para usar a edição portátil sem internet. Ela contém fotos, sons, modelos de elevação e texturas. Use um navegador com WebGL 2 para a exploração livre e o mapa.

## Exploração em primeira pessoa

Selecione uma das sete vistas e clique em **Explorar livremente** ou pressione **W**. A visita começa em Tunnel View. Para abrir diretamente no modo de exploração no servidor local, use [Jogar](http://127.0.0.1:5173/#jogar).

Clique na paisagem para controlar a câmera com o mouse. Pressione Esc para liberar o cursor. Também dá para arrastar a imagem com o mouse ou com o dedo. No celular, use o controle à esquerda e estenda mais o gesto para correr. O botão com seta à direita serve para pular.

| Controle durante a caminhada | Ação |
| --- | --- |
| W, A, S, D | Avançar, mover para a esquerda, recuar e mover para a direita |
| Shift + direção | Correr |
| Espaço | Pular |
| ↑ e ↓ | Avançar e recuar |
| ← e →, Page Up e Page Down | Girar e olhar para cima ou para baixo |
| M ou minimapa | Pausar e abrir o mapa de exploração |
| B ou roda do mouse | Usar binóculos ou ajustar a aproximação |
| C | Salvar uma foto da paisagem em JPEG |
| T | Alternar entre dia claro, entardecer e neve |
| V | Ligar ou desligar o som |
| F | Tela cheia |
| H | Ocultar ou mostrar os controles |
| ? | Mostrar novamente os atalhos |
| Esc | Soltar o mouse, sair do mapa ou abrir o mapa com o mouse solto |

No mapa, toque em um nome ou em qualquer ponto do relevo. **Ir até lá** posiciona você perto do ponto escolhido e zera a distância daquela caminhada. **Marcar destino** mostra a direção em linha reta até o ponto. Para retirar a marca, reabra o mapa e clique em **Remover destino**. O norte fica no alto do mapa. As linhas douradas representam caminhos e as azuis, cursos d’água.

Experimente chegar a Mirror Lake ao entardecer, caminhar pela margem e fotografar o reflexo. Em Glacier Point, use os binóculos para ver o Half Dome. Para voltar às vistas fotográficas, libere o mouse e clique no X.

## Visita fotográfica

- Experimente fones de ouvido e tela cheia. A visita começa em Tunnel View, em dia claro. O botão de som liga a paisagem sonora.
- Arraste para explorar os limites da foto, aproxime com a roda ou dois dedos e selecione um nome para saber mais. As miniaturas mudam a parada.
- No mapa circular, escolha um destino ou **Sobrevoar o vale**. Arraste para girar o mapa ou olhar para os lados durante o voo. Use Shift ao arrastar para deslocar o mapa.
- Em **Opções da visita**, há um passeio guiado por textos, ajustes de som e movimento e a opção de guardar um cartão-postal em JPEG.

| Tecla nas vistas | Ação |
| --- | --- |
| ← e → | Mudar de parada |
| + e − | Ajustar zoom |
| R | Centralizar |
| S | Alternar áudio |
| P | Começar ou encerrar o passeio |
| M | Abrir ou fechar o mapa |
| C | Baixar cartão-postal |
| H | Ocultar ou restaurar controles |
| F | Alternar tela cheia |
| Esc | Fechar o painel ou sair do modo atual |

## O que foi simulado

As sete vistas são fotografias reais com movimento de câmera limitado ao enquadramento de cada foto. A água, as aves, a luz e os flocos recebem efeitos digitais. Há fotografias específicas de inverno para Tunnel View, Valley View e Mirror Lake e uma de entardecer para Tunnel View.

O cenário em primeira pessoa cobre uma área contínua de cerca de 27 × 19 km do vale de Yosemite e arredores. Há uma margem técnica de 70 m na borda externa. O modelo de elevação tem amostras espaçadas aproximadamente a cada 15 m. O jogo interpola o relevo, acrescenta irregularidades ao solo, acomoda os sete pontos iniciais e usa ortoimagens, traçados do National Park Service e linhas hidrográficas do USGS como referência. Os trajetos servem para orientação e não limitam a caminhada.

As posições e altitudes são aproximadas. A vegetação, os obstáculos, o clima, as larguras e profundidades dos rios e as quedas são simulados. Faltam construções e parte da infraestrutura real do parque. É possível atravessar água rasa, descer encostas e usar a viagem rápida para sair de terrenos difíceis. A simulação não representa condições atuais de visita e não deve ser usada para navegação real.

As gravações de pássaros, vento, água e passos são de outros locais. O som grave da queda d’água é sintetizado. Veja [fontes, autores e licenças](public/fontes.txt) e [créditos das fotos](public/images/credits.json).

## Desenvolvimento

Use Node.js 24 e npm. Para executar os testes de navegador, tenha o Google Chrome instalado.

```sh
npm ci
npm run dev
```

- `npm run build` verifica os tipos e gera o site estático em `dist/`.
- `npm run preview` serve a versão de produção localmente.
- `npm run portable` gera o arquivo único `Yosemite.html` na raiz. Ele pode ser movido e aberto com dois cliques.
- `npm test` gera a edição portátil e testa a navegação no Chrome com a rede desativada.

O aplicativo usa recursos locais. Apenas os links externos de referência precisam de conexão.

[Como avaliar o realismo da floresta e das quedas](REALISMO.md)
