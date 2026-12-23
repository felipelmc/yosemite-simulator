export type Weather = 'sun' | 'dusk' | 'snow'
export const weatherNames = { sun: 'Dia claro', dusk: 'Entardecer', snow: 'Nevando' }

type Mark = [name: string, x: number, y: number]
export type Frame = {
  image: string
  center: [number, number]
  // Half-lengths of the field of view are constrained to the bounds of the photograph.
  width: number
  marks: Mark[]
  cascade?: [x: number, y: number, radius: number, height: number]
  water?: number
  sky?: number
}
export type Place = {
  name: string
  area: string
  lat: number
  lon: number
  alt: string
  bearing: number
  text: string
  sound: [wind: number, birds: number, stream: number, falls: number]
  sun: Frame
  snow?: Frame
  dusk?: Frame
}

export const places: Place[] = [
  {
    name: 'Tunnel View',
    area: 'Yosemite Valley',
    lat: 37.7156,
    lon: -119.6769,
    alt: '1.340',
    bearing: 76,
    text: 'O túnel termina e, de repente, o vale inteiro aparece. Procure a ponta do Half Dome entre os paredões. À direita, o fio branco no meio do granito é a queda Bridalveil.',
    sound: [0.5, 0.36, 0.01, 0.05],
    sun: {
      image: 'tunnel',
      center: [0.49, 0.537],
      width: 0.691,
      sky: 0.35,
      marks: [
        ['El Capitan', 0.369, 0.442],
        ['Half Dome', 0.5, 0.564],
        ['Bridalveil Fall', 0.625, 0.667],
      ],
      cascade: [0.631, 0.618, 0.007, 0.102],
    },
    snow: {
      image: 'tunnel-snow',
      center: [0.498, 0.46],
      width: 0.873,
      sky: 0.22,
      marks: [
        ['El Capitan', 0.251, 0.22],
        ['Half Dome', 0.509, 0.368],
        ['Bridalveil Fall', 0.717, 0.492],
      ],
      cascade: [0.717, 0.45, 0.003, 0.074],
    },
    dusk: {
      image: 'tunnel-dusk',
      center: [0.49, 0.48],
      width: 0.91,
      marks: [
        ['El Capitan', 0.239, 0.24],
        ['Half Dome', 0.507, 0.435],
        ['Bridalveil Fall', 0.735, 0.571],
      ],
      cascade: [0.736, 0.514, 0.006, 0.135],
    },
  },
  {
    name: 'Valley View',
    area: 'Rio Merced',
    lat: 37.717,
    lon: -119.6619,
    alt: '1.190',
    bearing: 63,
    text: 'Você está na margem do Merced. Repare nas ilhas de capim entre as pedras. Acima delas dá para reconhecer o mesmo El Capitan que se via da saída do túnel.',
    sound: [0.28, 0.32, 0.8, 0.08],
    sun: {
      image: 'valley',
      center: [0.51, 0.514],
      width: 0.822,
      water: 0.57,
      marks: [
        ['El Capitan', 0.389, 0.267],
        ['Bridalveil Fall', 0.682, 0.396],
        ['Rio Merced', 0.505, 0.681],
      ],
      cascade: [0.686, 0.357, 0.004, 0.084],
    },
    snow: {
      image: 'valley-snow',
      center: [0.504, 0.49],
      width: 0.89,
      water: 0.78,
      marks: [
        ['El Capitan', 0.236, 0.208],
        ['Rio Merced', 0.564, 0.81],
      ],
    },
  },
  {
    name: 'El Capitan',
    area: 'El Capitan Meadow',
    lat: 37.7246,
    lon: -119.6309,
    alt: '1.210',
    bearing: 346,
    text: 'Olhe para os carros ao pé das árvores. Eles dão uma ideia da escala da parede de granito que se ergue mais de 900 metros acima do vale.',
    sound: [0.34, 0.58, 0.03, 0.02],
    sun: {
      image: 'capitan',
      center: [0.49, 0.469],
      width: 0.887,
      marks: [
        ['The Nose', 0.373, 0.376],
        ['El Capitan Meadow', 0.664, 0.867],
      ],
    },
  },
  {
    name: 'Yosemite Falls',
    area: 'Yosemite Valley',
    lat: 37.743,
    lon: -119.5922,
    alt: '1.210',
    bearing: 351,
    text: 'A água desce em três etapas, num total de 740 metros. Daqui, a parte que mais se destaca é a primeira queda. As copas escondem o restante da descida.',
    sound: [0.3, 0.34, 0.06, 0.53],
    sun: {
      image: 'falls',
      center: [0.507, 0.46],
      width: 0.846,
      marks: [
        ['Upper Yosemite Fall', 0.512, 0.32],
        ['Yosemite Point', 0.672, 0.168],
      ],
      cascade: [0.522, 0.234, 0.017, 0.307],
    },
  },
  {
    name: 'Mirror Lake',
    area: 'Tenaya Canyon',
    lat: 37.7477,
    lon: -119.5494,
    alt: '1.250',
    bearing: 52,
    text: 'Nas manhãs sem vento, a água do Tenaya Creek devolve uma segunda imagem das montanhas. O lago muda de tamanho com as estações e, no fim do verão, pode parecer um campo.',
    sound: [0.16, 0.54, 0.21, 0.01],
    sun: {
      image: 'mirror',
      center: [0.51, 0.5],
      width: 0.9,
      water: 0.609,
      sky: 0.24,
      marks: [
        ['Mount Watkins', 0.469, 0.306],
        ['Tenaya Canyon', 0.62, 0.368],
        ['Mirror Lake', 0.55, 0.756],
      ],
    },
    snow: {
      image: 'mirror-snow',
      center: [0.5, 0.52],
      width: 0.918,
      water: 0.74,
      marks: [
        ['Mount Watkins', 0.335, 0.453],
        ['Mirror Lake', 0.439, 0.781],
      ],
    },
  },
  {
    name: 'Vernal Fall',
    area: 'Mist Trail',
    lat: 37.7268,
    lon: -119.5485,
    alt: '1.380',
    bearing: 76,
    text: 'É daqui que vem o nome Mist Trail. Quando o rio Merced despenca da borda de granito, o vento leva as gotículas de água até os degraus da trilha.',
    sound: [0.24, 0.04, 0.36, 0.95],
    sun: {
      image: 'vernal',
      center: [0.582, 0.454],
      width: 0.827,
      marks: [
        ['Vernal Fall', 0.815, 0.32],
        ['Mist Trail', 0.267, 0.758],
      ],
      cascade: [0.841, 0.094, 0.107, 0.706],
    },
  },
  {
    name: 'Glacier Point',
    area: 'Sierra Nevada',
    lat: 37.7307,
    lon: -119.5736,
    alt: '2.199',
    bearing: 45,
    text: 'O Half Dome, tão pequeno na entrada do vale, agora ocupa a linha do horizonte. Abaixo da face vertical dele, o Tenaya Canyon se abre em direção ao fundo do vale.',
    sound: [0.7, 0.14, 0, 0.035],
    sun: {
      image: 'glacier',
      center: [0.543, 0.446],
      width: 0.85,
      sky: 0.26,
      marks: [
        ['North Dome', 0.201, 0.371],
        ['Tenaya Canyon', 0.488, 0.54],
        ['Half Dome', 0.709, 0.266],
      ],
    },
  },
]
export const landmarks: Record<string, [body: string, stop?: number]> = {
  'El Capitan': [
    'O granito se eleva mais de 900 metros a partir do vale. Na base, o prado oferece uma vista de perto da face escalada por alpinistas.',
    2,
  ],
  'Half Dome': [
    'De um lado, uma curva suave. Do outro, uma parede quase vertical. Em Glacier Point você consegue ver esse contraste de perfil.',
    6,
  ],
  'Bridalveil Fall': [
    'A água cai de uma altura de cerca de 190 metros. Quando sopra vento no vale, a coluna de água se desfaz no ar como um véu.',
    1,
  ],
  'Rio Merced': [
    'O rio acompanha o fundo do vale. Mais acima, ele passa pela borda de granito de Vernal Fall.',
    5,
  ],
  'The Nose': [
    'A aresta de granito que separa as duas grandes faces de El Capitan deu nome a uma das vias de escalada mais conhecidas do mundo.',
  ],
  'El Capitan Meadow': [
    'É da clareira entre a floresta e o rio que muitos visitantes tentam localizar escaladores na parede de granito.',
  ],
  'Upper Yosemite Fall': [
    'São 436 metros de queda livre antes que a água alcance as cascatas intermediárias. O degelo de primavera faz o volume de água aumentar.',
  ],
  'Yosemite Point': [
    'No alto da borda norte, o mirante fica a leste do ponto em que a água se lança sobre o vale.',
  ],
  'Mount Watkins': [
    'Na encosta norte do Tenaya Canyon, este maciço de granito aparece refletido em Mirror Lake quando a água está calma.',
  ],
  'Tenaya Canyon': [
    'O cânion se estende entre o Half Dome e o North Dome. No fundo, o Tenaya Creek alimenta Mirror Lake.',
    4,
  ],
  'Mirror Lake': [
    'Nesta parte do Tenaya Creek, a correnteza perde velocidade e permite que o reflexo se forme.',
  ],
  'Vernal Fall': [
    'O Merced se espalha sobre uma laje de granito antes de cair cerca de 97 metros até as rochas abaixo.',
  ],
  'Mist Trail': [
    'A trilha sobe pela margem do rio. Perto da queda, a névoa encobre parte dos degraus de pedra.',
  ],
  'North Dome': ['A cúpula de granito marca a margem norte do Tenaya Canyon, em frente ao Half Dome.'],
}
export function getFrame(place: Place, weather: Weather) {
  return place[weather] ?? place.sun
}
export function coordinates(p: Place) {
  return p.lat.toFixed(4) + '° N, ' + Math.abs(p.lon).toFixed(4) + '° O'
}
