registerDegMillManualModule("pt", {
  id: "mod-4-relief",
  num: "04",
  title: "Bitmap e Modelagem 3D de Relevo",
  pages: [
    {
      id: "p14-bitmap-vectorize",
      title: "Importação Bitmap e Vetorizar Imagem",
      lead: "Cada modo de escala, limiar Otsu, paleta de cores, filtro de ruído, suavidade e cantos.",
      meta: { menu: "Bitmap → Importar Imagem / Vetorizar", shortcut: "—", dock: "BitmapImportDialog e Configurações" },
      sections: [
        {
          id: "p14-bmp-imp",
          title: "Controles de Importação de Bitmap",
          keywords: ["tamanho fisico original", "ajustar ao modelo", "dpi customizado", "centralizar bitmap"],
          params: [
            { id: "p14-bi-1to1", name: "Tamanho Físico Original (1:1 Scanner)", unit: "Radio Button", desc: "Dimensiona a imagem exatamente pelo DPI físico salvo no arquivo.", keywords: ["1:1 scanner"] },
            { id: "p14-bi-fit", name: "Ajustar aos Limites do Modelo (Proporcional)", unit: "Radio Button", desc: "Escala proporcionalmente para ocupar o tamanho do bloco.", keywords: ["fit to model bounds"] },
            { id: "p14-bi-cdpi", name: "Sobrescrever DPI Customizado", unit: "Rádio + DPI", desc: "Permite digitar explicitamente o DPI antes de posicionar.", keywords: ["custom dpi"] },
            { id: "p14-bi-cen", name: "Centralizar bitmap importado no modelo", unit: "Checkbox", desc: "Alinha a imagem automaticamente no centro do modelo.", keywords: ["center imported bitmap"] }
          ]
        },
        {
          id: "p14-vectorize",
          title: "Parâmetros Individuais de Vetorizar Bitmap",
          keywords: ["fonte", "otsu", "limiar", "threshold", "reduzir cores", "speckle", "ruido", "suavidade", "cantos"],
          params: [
            { id: "p14-vz-src", name: "Fonte (Source)", unit: "Camada Ativa / Todas Visíveis Mescladas", desc: "Vetoriza a camada ativa ou mescla camadas visíveis por escurecimento.", keywords: ["active bitmap layer"] },
            { id: "p14-vz-otsu", name: "Limiar Automático (Otsu)", unit: "Checkbox", desc: "Calcula automaticamente o corte ótimo P&B pelo histograma da imagem.", keywords: ["otsu"] },
            { id: "p14-vz-thresh", name: "Limiar (Threshold)", unit: "0 – 255", desc: "Ajuste manual em escala de cinza quando Otsu automático está desligado.", keywords: ["threshold"] },
            { id: "p14-vz-colors", name: "Reduzir Cores (Paleta)", unit: "2 – 16 Amostras", desc: "Quantiza ilustrações coloridas em 2–16 tons clicáveis para extrair vetores por cor.", keywords: ["reduce colors", "colors"] },
            { id: "p14-vz-speckle", name: "Filtro de Ruído (Speckle)", unit: "0 – 100 px", desc: "Ignora manchas/poeira menores que a área especificada em pixels.", keywords: ["speckle"] },
            { id: "p14-vz-smooth", name: "Suavidade (Smooth)", unit: "0,00 – 1,00", desc: "Peso de suavização Bézier ao ajustar contornos orgânicos.", keywords: ["smooth"] },
            { id: "p14-vz-corners", name: "Cantos (Corners)", unit: "0,00 – 1,33", desc: "Sensibilidade de preservação de quinas vivas vs. arredondamento contínuo.", keywords: ["corners"] }
          ]
        }
      ]
    },
    {
      id: "p15-relief-image-edit",
      title: "Imagem para Relevo e Edição de Relevo 3D",
      lead: "Cada controle de Imagem para Relevo, Suavizar, Escalar Z, Offset, Zerar Interior/Exterior e Transformar Relevo.",
      meta: { menu: "Bitmap → Imagem para Relevo / Relevo → Editar", shortcut: "Shift+Del (Zerar)", dock: "Configurações da Ferramenta" },
      sections: [
        {
          id: "p15-rel-img",
          title: "Controles Individuais de Imagem para Relevo",
          keywords: ["canal", "luminancia", "z maximo", "z base", "gamma", "pre-suavizar", "baixo-relevo", "inverter profundidade", "zerar fundo"],
          params: [
            { id: "p15-ri-src", name: "Fonte e Canal", unit: "Luminância / R / G / B / Alfa", desc: "Seleciona camada e canal de cor que gera as cotas Z.", keywords: ["luminance", "channel"] },
            { id: "p15-ri-maxz", name: "Z Máximo (Max Z)", unit: "mm / in", desc: "Altitude máxima do relevo para pixels totalmente brancos.", keywords: ["max z"] },
            { id: "p15-ri-basez", name: "Z Base (Base Z)", unit: "mm / in", desc: "Espessura de base plana somada abaixo do relevo convertido.", keywords: ["base z"] },
            { id: "p15-ri-gamma", name: "Gamma", unit: "0,20 – 3,00", desc: "Curva tonal não linear para acentuar volumes médios ou contraste.", keywords: ["gamma"] },
            { id: "p15-ri-presm", name: "Pré-Suavização (Pre-Smooth)", unit: "0,0 – 5,0 px", desc: "Suaviza serrilhado de pixel antes da elevação 3D.", keywords: ["pre-smooth"] },
            { id: "p15-ri-bas", name: "Baixo-Relevo (Bas-Relief)", unit: "0 – 100 %", desc: "Comprime grandes variações preservando microdetalhes estilo moeda.", keywords: ["bas-relief"] },
            { id: "p15-ri-inv", name: "Inverter Profundidade (Escuro Alto)", unit: "Checkbox", desc: "Mapeia tons escuros como picos elevados e brancos como vales.", keywords: ["invert depth"] },
            { id: "p15-ri-zbg", name: "Zerar Fundo Puro + Limiar %", unit: "Checkbox + 0–30%", desc: "Zera margens uniformes impedindo ruído de usinagem sobre fundo liso.", keywords: ["zero pure background"] }
          ]
        },
        {
          id: "p15-rel-edit",
          title: "Suavizar, Escalar Z, Offset, Zerar e Transformar Relevo",
          keywords: ["raio", "passes", "edge guard", "feather edge", "fator escala", "altura alvo", "apenas z vertical", "zerar interior", "zerar exterior"],
          params: [
            { id: "p15-sm-rad", name: "Suavizar: Raio / Passes / Proteção de Borda (Edge Guard) / Feather Edge", unit: "0,2–15 mm / 1–10 / 0–100% / mm", desc: "Define largura de desfoque, repetições, preservação de cristas (Edge Guard %) e atenuação em bordas.", keywords: ["edge guard", "feather edge"] },
            { id: "p15-sc-fac", name: "Escalar Relevo: Fator de Escala (Scale Factor)", unit: "0,001 – 100,0 x", desc: "Multiplica alturas da camada ativa com atualização de faixa Z ao vivo.", keywords: ["scale factor"] },
            { id: "p15-sc-tgt", name: "Escalar Relevo: Altura Alvo (Target Height) e Recortar por Vetores", unit: "mm + Checkbox", desc: "Escala proporcionalmente até o pico atingir exatamente a altura alvo.", keywords: ["target height"] },
            { id: "p15-of-val", name: "Offset de Relevo (Casca 3D) + Apenas Deslocamento Z Vertical", unit: "±mm + Checkbox", desc: "Expande (+) ou contrai (-) normais da superfície 3D ou apenas eixo Z.", keywords: ["vertical z shift"] },
            { id: "p15-ze-inout", name: "Zerar Interior / Exterior de Vetor(es) + Feather Edge", unit: "mm Transição", desc: "Zera relevo dentro ou fora de contornos fechados com transição suave opcional.", keywords: ["zero inside", "zero outside"] },
            { id: "p15-tr-rel", name: "Transformar Relevo: W/H/Z, Proporção, Origem, dX/dY, Ângulo, Combinação", unit: "Camada Ativa", desc: "Redimensiona, movimenta, gira e mescla o relevo 3D em 5 modos.", keywords: ["transform relief", "z range"] }
          ]
        }
      ]
    },
    {
      id: "p16-shape-editor",
      title: "Editor de Formas (F12)",
      lead: "Cada perfil paramétrico, ângulo, limite de altura e modo de combinação do Editor de Formas.",
      meta: { menu: "Relevo → Criar → Editor de Formas...", shortcut: "F12", dock: "Configurações da Ferramenta" },
      sections: [
        {
          id: "p16-params",
          title: "Parâmetros Individuais do Editor de Formas",
          keywords: ["editor de formas", "f12", "domo", "piramide", "cone", "plano", "angulo", "altura do cone", "altura inicial", "draft angle", "raio automatico", "apice", "limit height", "combinacao"],
          params: [
            { id: "p16-prof", name: "Perfil da Forma", unit: "Domo / Pirâmide / Cone / Plano", desc: "Domo gera abaulamento curvo; Pirâmide e Cone faces inclinadas retas; Plano cria platô vertical.", keywords: ["dome", "pyramid", "cone", "flat"] },
            { id: "p16-ang", name: "Ângulo", unit: "0,1 – 89,9°", desc: "Inclinação inicial nas bordas para Domo e Pirâmide.", keywords: ["shape angle"] },
            { id: "p16-coneh", name: "Altura do Cone (Cone Height)", unit: "0,1 – 100,0 mm", desc: "Elevação do ápice quando perfil Cone está selecionado.", keywords: ["cone height"] },
            { id: "p16-starth", name: "Altura Inicial (Start Height)", unit: "-50,0 – 100,0 mm", desc: "Degrau vertical reto adicionado abaixo do contorno.", keywords: ["start height"] },
            { id: "p16-draft", name: "Ângulo de Saída (Draft Angle)", unit: "0,0 – 45,0°", desc: "Inclinação cônica aplicada sobre paredes verticais da Altura Inicial.", keywords: ["draft angle"] },
            { id: "p16-autorad", name: "Raio Automático e Ápice Automático", unit: "Checkboxes", desc: "Calcula curvatura e ápice geométrico automaticamente ou libera coordenadas manuais.", keywords: ["auto radius", "auto apex"] },
            { id: "p16-limh", name: "Modo Limite e Altura Limite (Limit Height)", unit: "Sem Limite / Limitar / Escalar", desc: "Achata topo excedente ou escala altura proporcionalmente ao teto escolhido.", keywords: ["limit height"] },
            { id: "p16-comb", name: "Modo de Combinação (6 Modos)", unit: "Add / Subtract / Merge High / Merge Low / Multiply / Replace", desc: "Mescla a forma gerada com o conteúdo existente na camada de relevo.", keywords: ["combine mode", "merge high", "multiply"] }
          ]
        }
      ]
    },
    {
      id: "p17-extrude-tworail",
      title: "Extrudar Relevo e Varredura por Dois Trilhos",
      lead: "Cada controle de trilhos guia, alinhamento de costura, seções transversais, escala e mesclagem.",
      meta: { menu: "Relevo → Criar → Extrudar / Varredura por Dois Trilhos", shortcut: "—", dock: "Configurações da Ferramenta" },
      sections: [
        {
          id: "p17-extrude",
          title: "Parâmetros Individuais de Extrudar Relevo",
          keywords: ["extrudar", "vetor guia", "perfil transversal", "espelhar meio-perfil", "escala altura", "offset z base"],
          params: [
            { id: "p17-ex-drive", name: "Vetor Guia (Drive) e Perfil Transversal", unit: "Slots + Inverter", desc: "Varre a seção aberta ao longo da linha guia escolhida (aceita Inverter Direção).", keywords: ["drive vector"] },
            { id: "p17-ex-mir", name: "Espelhar Meio-Perfil (Simétrico)", unit: "Checkbox", desc: "Completa perfis abertos pela metade espelhando simetricamente sobre o eixo guia.", keywords: ["mirror half-profile"] },
            { id: "p17-ex-sc", name: "Escala de Altura (Height Scale)", unit: "0,10 – 5,00 x", desc: "Multiplica altitude Z do perfil extrudado.", keywords: ["height scale"] },
            { id: "p17-ex-zoff", name: "Offset Z Base", unit: "-50,0 – 100,0 mm", desc: "Eleva ou rebaixa toda a extrusão antes de combinar.", keywords: ["base z offset"] }
          ]
        },
        {
          id: "p17-tworail",
          title: "Parâmetros Individuais de Varredura por Dois Trilhos",
          keywords: ["dois trilhos", "trocar trilhos", "auto-alinhar costura fechada", "seam shift", "pos", "entre trechos", "mescla suave"],
          params: [
            { id: "p17-2r-r12", name: "Trilhos Guia 1 e 2 (Inverter / Trocar Trilhos 1 ↔ 2)", unit: "2 Slots", desc: "Define bordas guia; Inverter corrige sentidos opostos e Trocar permuta Trilho 1 e 2.", keywords: ["swap rails"] },
            { id: "p17-2r-seam", name: "Auto-Alinhar Costura Fechada", unit: "Checkbox", desc: "Alinha automaticamente nós de início em trilhos fechados evitando torções.", keywords: ["auto-align closed seam"] },
            { id: "p17-2r-shift", name: "Deslocamento da Costura (Seam Shift)", unit: "-50,0 – 50,0 %", desc: "Ajusta manualmente fase percentual de alinhamento da costura fechada.", keywords: ["seam shift"] },
            { id: "p17-2r-sec", name: "Perfis Transversais (+ Pos %)", unit: "Lista Multisseção", desc: "Posiciona múltiplas seções em pontos explícitos (0–100%) ao longo dos trilhos.", keywords: ["cross section profiles"] },
            { id: "p17-2r-span", name: "Varrer Entre Trechos (Nó a Nó)", unit: "Checkbox", desc: "Sincroniza a varredura estritamente pelos índices de nós equivalentes.", keywords: ["sweep between spans"] },
            { id: "p17-2r-cos", name: "Mescla Suave de Seções (Cosseno)", unit: "Checkbox", desc: "Interpola suavemente entre perfis consecutivos sem quinas visíveis.", keywords: ["smooth section blend"] },
            { id: "p17-2r-hs", name: "Escala de Altura e Modo de Combinação", unit: "0,10–5,00x + 5 Modos", desc: "Multiplica elevação e define mesclagem na camada ativa.", keywords: ["two-rail height scale"] }
          ]
        }
      ]
    },
    {
      id: "p18-spin-weave-texture",
      title: "Girar/Tornear, Trançado, Textura e Emboss",
      lead: "Cada ângulo de revolução, folga de cruzamento trançado, passo de textura e compressão Emboss.",
      meta: { menu: "Relevo → Criar / Editar → Girar / Trançado / Textura / Emboss", shortcut: "—", dock: "Configurações da Ferramenta" },
      sections: [
        {
          id: "p18-spin-weave",
          title: "Controles de Girar/Tornear e Relevo Entrelaçado",
          keywords: ["girar", "tornear", "espelhar metade", "angulo inicial", "varredura", "escala z", "offset z", "trancado", "largura fita", "folga cruzamento"],
          params: [
            { id: "p18-sp-half", name: "Girar/Tornear: Espelhar Meio-Perfil", unit: "Checkbox", desc: "Gera formas torneadas simétricas a partir de meia curva aberta.", keywords: ["mirror half-profile"] },
            { id: "p18-sp-ang", name: "Girar/Tornear: Ângulo Inicial e Ângulo de Varredura", unit: "0–360° / 1–360°", desc: "Revoluciona setores parciais ou voltas completas 360°.", keywords: ["start angle", "sweep angle"] },
            { id: "p18-sp-z", name: "Girar/Tornear: Escala Z e Offset Z", unit: "0,10–5,00x / ±mm", desc: "Escala ou desloca altitude revolucionada antes de combinar.", keywords: ["z scale", "z offset"] },
            { id: "p18-wv-wh", name: "Trançado: Largura da Fita e Altura da Fita", unit: "0,5–50 / 0,1–30 mm", desc: "Controla largura transversal e coroamento máximo de cada fita.", keywords: ["ribbon width", "ribbon height"] },
            { id: "p18-wv-gap", name: "Trançado: Folga de Cruzamento e Offset Z", unit: "0–20 mm / ±mm", desc: "Folga vertical automática ao passar fitas por cima e por baixo nos cruzamentos.", keywords: ["crossing gap"] }
          ]
        },
        {
          id: "p18-tex-emb",
          title: "Controles de Textura e Alto-Relevo (Emboss)",
          keywords: ["textura", "recortar vetores", "covinhas concavas", "passo x", "passo y", "amplitude", "angulo", "emboss"],
          params: [
            { id: "p18-tx-clip", name: "Textura: Recortar pelos Vetores Fechados Selecionados", unit: "Checkbox", desc: "Aplica o padrão procedural apenas no interior dos vetores escolhidos.", keywords: ["clip to selected"] },
            { id: "p18-tx-dimp", name: "Textura: Covinhas Côncavas (Stipple)", unit: "Checkbox", desc: "Inverte calotas formando textura martelada côncava.", keywords: ["concave dimples", "stipple"] },
            { id: "p18-tx-pitch", name: "Textura: Passo X (Pitch X) e Passo Y (Pitch Y)", unit: "0,5 – 50,0 mm", desc: "Espaçamento repetitivo nas direções X e Y.", keywords: ["pitch x", "pitch y"] },
            { id: "p18-tx-amp", name: "Textura: Amplitude, Ângulo e Offset Z", unit: "0,05–20 mm / ±180°", desc: "Altura pico-a-vale da textura, inclinação e deslocamento Z.", keywords: ["amplitude", "texture angle"] },
            { id: "p18-em-tgt", name: "Emboss: Altura Alvo e Recorte Vetorial", unit: "mm + Checkbox", desc: "Comprime relevos profundos em altura reduzida preservando microdetalhes.", keywords: ["emboss", "target height"] }
          ]
        }
      ]
    },
    {
      id: "p19-sculpting",
      title: "Pincéis Interativos de Escultura 3D",
      lead: "Cada pincel, curva de atenuação, raio, força, raio de filtro, Z negativo e modo de exibição.",
      meta: { menu: "Relevo → Esculpir → ...", shortcut: "[ / ] (Raio)", dock: "Configurações da Ferramenta e 3D" },
      sections: [
        {
          id: "p19-params",
          title: "Parâmetros Individuais de Escultura 3D",
          keywords: ["suavizar", "depositar", "esculpir", "borrar", "borracha", "falloff", "hermite", "raio", "forca", "taxa maxima", "filter radius", "espacamento", "z negativo", "baseline", "sculpt display"],
          params: [
            { id: "p19-mode-sm", name: "Pincel: Suavizar (Smooth)", unit: "Botão de Pincel", desc: "Alisa degraus e transições bruscas da malha 3D.", keywords: ["smooth brush"] },
            { id: "p19-mode-dep", name: "Pincel: Depositar (Deposit)", unit: "Botão de Pincel", desc: "Adiciona massa/volume suavemente para cima ao arrastar.", keywords: ["deposit brush"] },
            { id: "p19-mode-carve", name: "Pincel: Esculpir / Cavar (Carve)", unit: "Botão de Pincel", desc: "Remove material suavemente para baixo acompanhando o traço.", keywords: ["carve brush"] },
            { id: "p19-mode-smudge", name: "Pincel: Borrar / Arrastar (Smudge)", unit: "Botão de Pincel", desc: "Empurra e deforma cristas existentes lateralmente na direção do mouse.", keywords: ["smudge brush"] },
            { id: "p19-mode-erase", name: "Pincel: Borracha (Eraser)", unit: "Botão de Pincel", desc: "Restaura a região pintada gradualmente para a referência salva em Resetar Baseline.", keywords: ["eraser brush"] },
            { id: "p19-falloff", name: "Curva de Atenuação (Falloff Curve)", unit: "Hermite / Cosseno / Esférica / Linear / Gaussiana / Plana", desc: "Define o perfil de pressão refletido no cursor duplo 3D (#D97724 externo, #38BDF8 núcleo).", keywords: ["falloff curve", "hermite", "gaussian"] },
            { id: "p19-radius", name: "Raio (Radius)", unit: "0,5–9999 mm ([ / ] ou Shift+Scroll)", desc: "Diâmetro do pincel ajustável ao vivo com [ e ] ou Shift+Roda do Mouse.", keywords: ["brush radius", "[", "]"] },
            { id: "p19-strength", name: "Força (Strength)", unit: "1 – 100 %", desc: "Intensidade aplicada a cada passada.", keywords: ["strength"] },
            { id: "p19-maxrate", name: "Taxa Máxima (Max Rate)", unit: "0,05 – 9999 mm", desc: "Teto máximo de deslocamento acumulado por pincelada contínua.", keywords: ["max rate"] },
            { id: "p19-filter", name: "Raio de Filtro / Filter Radius (Apenas Smooth)", unit: "0,5 – 9999 mm", desc: "Largura do núcleo de suavização; fica esmaecido quando outros pincéis estão ativos.", keywords: ["filter radius"] },
            { id: "p19-spacing", name: "Espaçamento do Traço (Stroke Spacing)", unit: "5 – 50 %", desc: "Distância percentual do raio entre aplicações sucessivas ao arrastar.", keywords: ["stroke spacing"] },
            { id: "p19-negz", name: "Permitir Z Negativo (Abaixo do Plano Zero)", unit: "Checkbox", desc: "Autoriza esculpir abaixo de Z=0; desmarcado trava exatamente em Z=0.", keywords: ["allow negative z"] },
            { id: "p19-clipmask", name: "Recortar por Vetores Fechados e Resetar Baseline", unit: "Checkbox + Botão", desc: "Limita a pintura dentro de contornos selecionados ou salva nova linha de base para a Borracha.", keywords: ["reset baseline", "clip mask"] },
            { id: "p19-disp", name: "Material 3D e Exibição de Escultura (Sculpt Display)", unit: "Nativo 1:1 / 1024px / 512px", desc: "Escolhe resolução visual para fluidez mantendo cálculos 1:1 reais.", keywords: ["sculpt display"] }
          ]
        }
      ]
    },
    {
      id: "p20-paste-3d",
      title: "Colar / Importar Modelo 3D (STL/OBJ/IGES/STEP)",
      lead: "Cada controle de posição, rotação, espelho, conversão de metros, escala e combinação em Colar Modelo 3D.",
      meta: { menu: "Relevo → Importar → Modelo 3D...", shortcut: "—", dock: "Paste3DModelDialog" },
      sections: [
        {
          id: "p20-params",
          title: "Controles Individuais de Colar Modelo 3D",
          keywords: ["posicao", "centralizar", "rotacionar", "deitar na mesa", "espelhar", "metros para mm", "ajustar ao material", "vincular", "modo de combinacao"],
          params: [
            { id: "p20-pos-xyz", name: "Posição X / Y / Z e Centralizar", unit: "mm + Botão", desc: "Posiciona a âncora na chapa e sobe/desce o plano de corte Z em relação ao Zero Plane.", keywords: ["position z", "center"] },
            { id: "p20-rot-xyz", name: "Rotação X / Y / Z e Espelho X / Y / Z", unit: "° + Checkboxes", desc: "Gira ao redor dos três eixos ou espelha ao longo de X, Y ou Z.", keywords: ["rotate", "mirror"] },
            { id: "p20-orient-flat", name: "Deitar na Mesa (Orient Flat)", unit: "Botão", desc: "Orienta automaticamente a maior face plana apoiada nivelada em Z=0.", keywords: ["orient flat"] },
            { id: "p20-unit-conv", name: "Metros → mm (×1000) e Ajustar ao Material", unit: "Botões", desc: "Corrige modelos exportados em metros multiplicando por 1000 ou encaixa nas dimensões do bloco.", keywords: ["meters to mm", "fit to material"] },
            { id: "p20-scale-xyz", name: "Tamanho e Escala X / Y / Z + Vincular X/Y/Z", unit: "mm / Fator + Vínculos", desc: "Trava proporção uniforme ou estica altura Z independentemente da base X/Y.", keywords: ["link z", "scale"] },
            { id: "p20-comb-mode", name: "Modo de Combinação", unit: "Mesclar Alto / Adicionar / Substituir / Mesclar Baixo", desc: "Projeta a malha 3D na camada ativa ao clicar em Aplicar ou Colar.", keywords: ["combine mode", "merge high"] }
          ]
        }
      ]
    }
  ]
});
