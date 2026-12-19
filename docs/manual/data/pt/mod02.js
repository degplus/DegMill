registerDegMillManualModule("pt", {
  id: "mod-2-model",
  num: "02",
  title: "Modelo, Material e Camadas",
  pages: [
    {
      id: "p04-model-setup",
      title: "Configuração, Tamanho, Origem e Transformações",
      lead: "Cada campo individual em Novo Modelo, Definir Tamanho, Posição/Origem, Bordas e transformações do modelo.",
      meta: { menu: "Modelo → ...", shortcut: "Ctrl+N (Novo)", dock: "Diálogos de Modelo" },
      sections: [
        {
          id: "p04-dim-origin",
          title: "Dimensões, Origem e Resolução",
          keywords: ["largura", "altura", "unidades", "origem", "resolucao", "ancora", "ajustar modelo"],
          intro: "<p>Em todo o DegMill, a coordenada de referência canônica <code>(X=0, Y=0)</code> ao centralizar na origem ou digitar coordenadas é o <strong>centro da Bounding Box combinada</strong> (salvo modo explícito de canto).</p>",
          params: [
            { id: "p04-width", name: "Largura (X)", unit: "mm / in", desc: "Comprimento horizontal X do bloco de trabalho.", keywords: ["width", "largura"] },
            { id: "p04-height", name: "Altura (Y)", unit: "mm / in", desc: "Dimensão vertical Y da área de trabalho.", keywords: ["height", "altura"] },
            { id: "p04-units", name: "Unidades", unit: "Milímetros (mm) / Polegadas (in)", desc: "Define unidade de exibição e entrada do modelo atual.", keywords: ["units"] },
            { id: "p04-origin", name: "Ponto de Origem (0, 0)", unit: "Inferior Esquerdo / Centro / 3 Cantos", desc: "Define (0,0) no Centro ou em qualquer um dos 4 cantos (Inferior Esquerdo é padrão de máquina CNC).", keywords: ["origin", "bottom-left", "center"] },
            { id: "p04-res", name: "Resolução da Matriz de Relevo 3D", unit: "Pixels (Largura × Altura)", desc: "Define densidade da grade heightfield 3D em Novo Modelo / Ajustar Resolução.", keywords: ["resolution", "adjust resolution"] },
            { id: "p04-anchor", name: "Ponto Âncora de Expansão / Redução", unit: "Diálogo Definir Tamanho", desc: "Escolhe qual canto ou centro fica fixo ao redimensionar o bloco.", keywords: ["set size", "anchor point"] },
            { id: "p04-fit-vec", name: "Ajustar Modelo aos Vetores...", unit: "Menu Modelo", desc: "Enquadra a área útil exatamente ao redor dos vetores existentes com margem opcional.", keywords: ["fit model to vectors"] },
            { id: "p04-set-pos", name: "Definir Posição / Origem...", unit: "Menu Modelo", desc: "Move a origem (0,0) após criar arte deslocando vetores, bitmaps e guias sincronizados.", keywords: ["set position"] }
          ]
        },
        {
          id: "p04-borders-ops",
          title: "Adicionar Borda, Espelhar, Rotacionar, Recortar e Inverter Z",
          keywords: ["borda", "simetrica", "individual", "espelhar", "rotacionar", "recortar", "inverter modelo z"],
          params: [
            { id: "p04-border-sym", name: "Borda Simétrica (Todos os 4 Lados)", unit: "mm / in", desc: "Adiciona largura igual em todos os lados em Modelo → Adicionar Borda.", keywords: ["symmetrical border"] },
            { id: "p04-border-ind", name: "Bordas Individuais (Esquerda / Direita / Inferior / Superior)", unit: "mm / in", desc: "Expande margens específicas de forma independente.", keywords: ["individual borders"] },
            { id: "p04-mirror-h", name: "Espelhar Horizontal (Inverter X)", unit: "Modelo → Espelhar Modelo", desc: "Espelha vetores, bitmaps e relevo da esquerda para a direita.", keywords: ["flip x", "mirror horizontal"] },
            { id: "p04-mirror-v", name: "Espelhar Vertical (Inverter Y)", unit: "Modelo → Espelhar Modelo", desc: "Espelha todo o projeto de cima para baixo.", keywords: ["flip y", "mirror vertical"] },
            { id: "p04-mirror-both", name: "Espelhar Ambos", unit: "Modelo → Espelhar Modelo", desc: "Inverte os dois eixos X e Y simultaneamente.", keywords: ["mirror both"] },
            { id: "p04-rot-90cw", name: "Rotacionar 90° Sentido Horário", unit: "Modelo → Rotacionar", desc: "Gira bloco e conteúdo em 90° horários.", keywords: ["rotate clockwise"] },
            { id: "p04-rot-90ccw", name: "Rotacionar 90° Anti-Horário", unit: "Modelo → Rotacionar", desc: "Gira bloco e conteúdo em 90° anti-horários.", keywords: ["rotate counter-clockwise"] },
            { id: "p04-rot-180", name: "Rotacionar 180°", unit: "Modelo → Rotacionar", desc: "Inverte todo o modelo em 180°.", keywords: ["rotate 180"] },
            { id: "p04-crop", name: "Recortar Modelo", unit: "Menu Modelo", desc: "Recorta área útil e malha 3D aos limites do vetor fechado selecionado.", keywords: ["crop model"] },
            { id: "p04-invert-z", name: "Inverter Modelo Z", unit: "Menu Modelo", desc: "Inverte alturas Z (transforma relevo positivo em molde negativo) com suporte a Desfazer.", keywords: ["invert model z"] }
          ]
        }
      ]
    },
    {
      id: "p05-material-setup",
      title: "Configuração do Material (Espessura Z e Folgas)",
      lead: "Cada controle em Percursos → Configuração do Material... (Atalho: Z).",
      meta: { menu: "Percursos → Configuração do Material...", shortcut: "Z", dock: "MaterialSetupDialog" },
      sections: [
        {
          id: "p05-mat-params",
          title: "Espessura, Referência Z-Zero e Alturas de Segurança",
          keywords: ["espessura", "z zero", "topo", "mesa", "top offset", "bottom offset", "safe z", "home z"],
          params: [
            { id: "p05-thickness", name: "Espessura do Material (d)", unit: "mm / in", desc: "Espessura física medida da chapa ou madeira fixada na mesa.", keywords: ["material thickness"] },
            { id: "p05-zzero-top", name: "Topo do Material (Z = 0 na Superfície)", unit: "Radio Button", desc: "Define Z=0 no topo da peça; cortes descem em Z negativo (padrão para gravação e V-Bit).", keywords: ["top of material", "z zero"] },
            { id: "p05-zzero-bot", name: "Base do Material (Z = 0 na Mesa / Sacrifício)", unit: "Radio Button", desc: "Define Z=0 na mesa de sacrifício protegendo a cama em cortes passantes.", keywords: ["machine bed", "spoilboard"] },
            { id: "p05-top-offset", name: "Posição do Modelo: Folga Superior (Top Offset)", unit: "mm / in", desc: "Material deixado acima do pico mais alto do relevo 3D.", keywords: ["top offset"] },
            { id: "p05-bot-offset", name: "Posição do Modelo: Folga Inferior (Bottom Offset)", unit: "mm / in", desc: "Espessura sólida preservada sob o ponto mais baixo do relevo até a mesa.", keywords: ["bottom offset"] },
            { id: "p05-safe-z", name: "Z de Segurança (Safe Z)", unit: "mm / in", desc: "Altura livre acima de grampos e fixações para deslocamentos rápidos G0.", keywords: ["safe z"] },
            { id: "p05-home-x", name: "Home X", unit: "mm / in", desc: "Coordenada X de início/estacionamento final.", keywords: ["home x"] },
            { id: "p05-home-y", name: "Home Y", unit: "mm / in", desc: "Coordenada Y de início/estacionamento final.", keywords: ["home y"] },
            { id: "p05-home-z", name: "Home Z", unit: "mm / in", desc: "Altura Z de estacionamento (deve ser ≥ Safe Z).", keywords: ["home z"] }
          ]
        }
      ]
    },
    {
      id: "p06-layers",
      title: "Camadas de Vetores, Relevo e Bitmap",
      lead: "Cada controle individual nas três docas de camadas.",
      meta: { menu: "Janela → Camadas de Vetores/Relevo/Bitmap", shortcut: "—", dock: "Abas Direitas" },
      sections: [
        {
          id: "p06-vec-rel",
          title: "Controles de Camadas Vetoriais e de Relevo",
          keywords: ["camadas de vetores", "camadas de relevo", "adicionar", "mesclar alto", "subtrair", "mesclar baixo", "substituir"],
          params: [
            { id: "p06-vl-vis", name: "Visibilidade Vetorial (Vis)", unit: "Col 0 Olho", desc: "Oculta ou exibe vetores da camada; clique no cabeçalho alterna todas.", keywords: ["visibility", "vector layer"] },
            { id: "p06-vl-lock", name: "Bloqueio de Camada (Lock)", unit: "Col 1 Cadeado", desc: "Impede seleção ou edição acidental dos vetores da camada.", keywords: ["lock"] },
            { id: "p06-vl-color", name: "Cor da Camada e Ordenação", unit: "Col 2 / Col 3", desc: "Atribui cor dos traços não selecionados e ordena lista A–Z / Z–A.", keywords: ["color", "sort"] },
            { id: "p06-rl-add", name: "Combinação Relevo: Adicionar (+)", unit: "ReliefLayersDock", desc: "Soma altitudes Z sobre camadas inferiores.", keywords: ["add", "relief combine"] },
            { id: "p06-rl-high", name: "Combinação Relevo: Mesclar Alto", unit: "ReliefLayersDock", desc: "Mantém a maior altitude Z pixel a pixel entre camadas.", keywords: ["merge high"] },
            { id: "p06-rl-sub", name: "Combinação Relevo: Subtrair (-)", unit: "ReliefLayersDock", desc: "Subtrai altitudes para entalhar detalhes côncavos.", keywords: ["subtract"] },
            { id: "p06-rl-low", name: "Combinação Relevo: Mesclar Baixo", unit: "ReliefLayersDock", desc: "Mantém a menor altitude Z pixel a pixel.", keywords: ["merge low"] },
            { id: "p06-rl-rep", name: "Combinação Relevo: Substituir", unit: "ReliefLayersDock", desc: "Sobrescreve camadas inferiores onde esta camada tiver valor não nulo.", keywords: ["replace"] }
          ]
        },
        {
          id: "p06-bmp-dock",
          title: "Controles da Doca Camadas de Bitmap",
          keywords: ["bitmap", "contraste", "opacidade", "x y ref", "centro", "canto", "rot", "pivo", "1:1 dpi"],
          params: [
            { id: "p06-bl-contrast", name: "Contraste (Clareamento)", unit: "0 – 100 %", desc: "Clareia a imagem para destacar vetores traçados por cima.", keywords: ["contrast"] },
            { id: "p06-bl-opacity", name: "Opacidade (Alfa)", unit: "0 – 100 %", desc: "Controla transparência da folha bitmap.", keywords: ["opacity"] },
            { id: "p06-bl-xyref", name: "Ref X, Y (Centro | Canto)", unit: "Botão Segmentado", desc: "Define se edições numéricas em X/Y/W/H mantêm fixo o centro (padrão) ou canto.", keywords: ["x y ref", "center", "corner"] },
            { id: "p06-bl-rot", name: "Rot (°), Passo e Resetar Pivô", unit: "° + Botão", desc: "Rotaciona numericamente por incrementos ou livremente ao destravar cadeado; Resetar Pivô volta ao centro.", keywords: ["rot", "reset pivot"] },
            { id: "p06-bl-dpi", name: "1:1 DPI / Definir DPI... / Ajustar Modelo", unit: "3 Botões", desc: "Restaura escala física do scanner, define DPI explícito ou enquadra no modelo.", keywords: ["1:1 dpi", "set dpi", "fit model"] }
          ]
        }
      ]
    }
  ]
});
