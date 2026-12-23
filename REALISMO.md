# O que observar ao caminhar pelo vale

## A floresta em movimento

Uma pedra à beira da trilha precisa continuar sendo a mesma pedra depois que a câmera passa por ela. Nas primeiras versões, algumas pedras trocavam de malha de acordo com a distância até o centro de uma célula. Ao cruzar o limite entre duas células, a silhueta podia mudar de uma vez. Agora o tamanho e a posição no terreno determinam a malha. A câmera controla apenas a visibilidade à distância.

A lógica é parecida para o capim, os brotos e os galhos. Os detalhes mais próximos começam a aparecer enquanto ainda estão dentro da área de sobreposição entre duas células. As copas próximas têm orientação fixa no mundo. À distância, as árvores usam menos geometria. Ainda é possível perceber a troca de detalhe, em especial em encostas abertas ou com os binóculos.

![Troncos e vegetação sob as copas](capturas/v2.1/woods.jpg)

### Como testar

1. Em **1**, siga até as árvores e caminhe devagar, olhando para o chão e os troncos. Depois, volte pelo mesmo caminho. Um objeto próximo deve manter posição e forma.
2. Em **8**, aperte **E** e pedale entre as cabanas. Observe as bordas do caminho em velocidade e freie com **Espaço**.
3. Em **6**, caminhe em direção à queda. Preste atenção na distância entre a água e as pedras. Em **9**, vire de costas para a cachoeira e ouça a mudança de direção do som com fones.

O comando `--continuity` compara quadros de 1280 × 720 com tempo e vento congelados. A câmera se desloca dois milímetros entre duas posições em lados opostos do limite de atualização. Em 12 travessias no M4 Pro, a maior fração de pixels com variação superior a 40 níveis no canal verde foi 0,637%. A medição ajuda a encontrar saltos grandes. Ela não mede cada objeto, a fluidez em movimento nem todas as condições de luz.

O comando `--benchmark` mede cinco cenas em 2560 × 1080 fora da tela. No mesmo computador, as médias de tempo de GPU por cena ficaram entre 5,27 e 15,31 ms. O custo da água aumenta porque ela exige uma segunda vista para os reflexos. A taxa final na tela também depende do monitor, da resolução escolhida e do trabalho da CPU.

## Referências e próximos experimentos

**O chão sob as árvores.** A equipe de [The Vanishing of Ethan Carter](https://www.theastronauts.com/2014/03/visual-revolution-vanishing-ethan-carter/) descreve o uso de fotogrametria e o problema da repetição de texturas. O simulador combina materiais fotográficos da Poly Haven, relevo de superfície, folhas e modelos de vegetação. Um próximo experimento seria comparar fotos de referência do vale com três trechos de cinco metros, um de agulhas de pinheiro, outro de granito molhado e um de solo seco. O ponto principal seria acertar o tamanho relativo das folhas, raízes e pedrinhas.

**Vento e som.** Em [theHunter: Call of the Wild](https://callofthewild.thehunter.com/en), a relação entre tempo, vento e som faz parte da exploração. Aqui as folhas se mexem, e o som muda com a altitude, a posição e o deslocamento. Uma melhoria seria propagar a mesma rajada pelas copas, pelo capim, pela névoa da queda e pelo áudio. Um bom teste seria acompanhar uma rajada atravessar toda a clareira.

**Vernal Fall.** A [descrição da Mist Trail pelo National Park Service](https://www.nps.gov/yose/planyourvisit/vernalnevadatrail.htm) chama a atenção para a quantidade de água suspensa no ar. Hoje a queda usa várias camadas animadas, névoa e partículas. O próximo passo seria simular a umidade em cada superfície próxima, para que as pedras que recebem mais água escureçam e reflitam o céu conforme o vento muda.

**Curry Village.** O [guia de arquitetura do parque](https://www.nps.gov/yose/learn/management/upload/senseofplace.pdf) mostra como a implantação muda entre as tendas e as cabanas de madeira. Hoje o conjunto é interpretativo. Uma segunda passagem poderia posicionar cada construção com base em plantas, fotos de fachada e medidas verificadas, começando pela chegada à vila.
