registerDegMillManualModule("pt", {
  id: "mod-5-cam2d",
  num: "05",
  title: "Banco de Ferramentas e CAM 2D",
  pages: [
    {
      id: "p21-tool-database",
      title: "Banco de Ferramentas e Parâmetros de Fresa",
      lead: "Cada família de fresa (9 geometrias), cota geométrica, avanço/passo e campo de pinça/suporte no banco SQLite.",
      meta: { menu: "Percursos → Banco de Ferramentas...", shortcut: "Ctrl+D", dock: "ToolDatabaseDialog / ToolEditorDialog" },
      sections: [
        {
          id: "p21-types",
          title: "Geometrias Suportadas (Todos os 9 Tipos)",
          keywords: ["fresa reta", "esferica", "esferica conica", "v-bit", "gravacao", "bull nose", "broca", "roundover", "form tool"],
          params: [
            { id: "p21-t-endmill", name: "Tipo: Fresa Reta (End Mill)", unit: "Cilíndrica Topo Plano", desc: "Fresa de topo reto para Perfilado 2D, Cavidades, Desbaste Z-Level e limpeza plana.", keywords: ["end mill"] },
            { id: "p21-t-ball", name: "Tipo: Esférica (Ball Nose)", unit: "Ponta Hemisférica (R = D/2)", desc: "Ponta esférica para Acabamento 3D suave em relevos e superfícies orgânicas.", keywords: ["ball nose"] },
            { id: "p21-t-tapered", name: "Tipo: Esférica Cônica (Tapered Ball Nose)", unit: "Ponta + Ângulo Cônico + Altura", desc: "Haste cônica reforçada com ponta esférica fina ideal para relevos 3D profundos.", keywords: ["tapered ball nose"] },
            { id: "p21-t-vbit", name: "Tipo: V-Bit (Cônica)", unit: "Diâmetro + Ângulo V Total", desc: "Ponta cônica em V para Entalhe V-Bit, chanfros, letreiros e marchetaria.", keywords: ["v-bit"] },
            { id: "p21-t-engrave", name: "Tipo: Gravação (Engraving)", unit: "Ângulo V + Ponta Plana (d_tip)", desc: "Ponta cônica com base plana microscópica para gravação fina em latão, acrílico e PCB.", keywords: ["engraving", "tip diameter"] },
            { id: "p21-t-bull", name: "Tipo: Bull Nose (Tórica)", unit: "Diâmetro + Raio de Canto", desc: "Fundo plano com cantos arredondados para cavidades lisas e semi-acabamento 3D.", keywords: ["bull nose", "corner radius"] },
            { id: "p21-t-drill", name: "Tipo: Broca (Drill)", unit: "Diâmetro + Ângulo da Ponta", desc: "Broca dedicada para furação axial direta ou pica-pau (Peck Drilling).", keywords: ["drill", "peck drilling"] },
            { id: "p21-t-roundover", name: "Tipo: Quebra-Canto (Roundover)", unit: "Ponta + Raio + Altura de Corte", desc: "Fresa côncava de raio para perfilar cantos arredondados no percurso Roundover 2D.", keywords: ["roundover"] },
            { id: "p21-t-form", name: "Tipo: Ferramenta de Forma (Form Tool)", unit: "Criar Ferramenta de Forma...", desc: "Revoluciona meio-perfil vetorial direito desenhado no canvas para criar fresas de moldura customizadas.", keywords: ["form tool"] }
          ]
        },
        {
          id: "p21-fields",
          title: "Parâmetros Individuais de Geometria, Corte e Pinça",
          keywords: ["descricao", "numero ferramenta", "grupo", "material", "diametro", "stepdown", "stepover", "rpm", "avanco", "mergulho", "pinca", "flute", "stickout"],
          params: [
            { id: "p21-f-desc", name: "Descrição, Nº Ferramenta (T), Grupo e Material", unit: "Texto / Inteiro / Metal Duro-HSS-PCD", desc: "Nome exibido, posição T[T] para ATC, pasta de organização e liga cortante.", keywords: ["tool no", "carbide"] },
            { id: "p21-f-diam", name: "Diâmetro (D)", unit: "mm / in", desc: "Diâmetro externo real usado para compensação radial de percursos.", keywords: ["diameter"] },
            { id: "p21-f-geom", name: "Ângulo V / Raio de Canto / Ponta (d_tip) / Altura de Corte (H)", unit: "° / mm", desc: "Dimensões específicas atualizadas ao vivo no Diagrama da Ferramenta.", keywords: ["v-angle", "cut height"] },
            { id: "p21-f-stepdown", name: "Passo Vertical (Stepdown)", unit: "mm / in", desc: "Profundidade máxima cortada em cada passe Z até atingir a Profundidade Final.", keywords: ["stepdown", "passo vertical"] },
            { id: "p21-f-stepover", name: "Passo Lateral (Stepover)", unit: "mm e % do Diâmetro", desc: "Deslocamento lateral entre passes adjacentes. Menor (8–15%) deixa acabamento 3D liso; maior (35–50%) acelera cavidades.", keywords: ["stepover", "passo lateral"] },
            { id: "p21-f-rpm", name: "Rotação do Spindle (Spindle Speed)", unit: "RPM", desc: "Velocidade angular do eixo-árvore emitida como S[S] no G-Code.", keywords: ["spindle speed", "rpm"] },
            { id: "p21-f-feed", name: "Avanço de Corte (Feed Rate)", unit: "mm/min (ou in/min)", desc: "Velocidade horizontal XY de avanço cortando material (G1/G2/G3).", keywords: ["feed rate"] },
            { id: "p21-f-plunge", name: "Avanço de Mergulho (Plunge Rate)", unit: "mm/min (ou in/min)", desc: "Velocidade vertical Z ao penetrar o material.", keywords: ["plunge rate"] },
            { id: "p21-f-holder", name: "Pinça, Diâmetro Externo, Comprimento de Corte (Flute) e Stickout", unit: "ER20 / Tupia / Custom (mm)", desc: "Metadados do conjunto de fixação (0 = Auto) exportáveis em JSON.", keywords: ["holder standard", "flute length", "stickout"] }
          ]
        }
      ]
    },
    {
      id: "p22-cam-profile",
      title: "Percurso de Perfil 2D (Cada Controle)",
      lead: "Referência 1-para-1 de todos os campos dentro do painel de Percurso de Perfil 2D.",
      meta: { menu: "Percursos → Novo Percurso 2D → Percurso de Perfil 2D...", shortcut: "—", dock: "Painel de Percurso" },
      sections: [
        {
          id: "p22-side-allow",
          title: "Lado de Corte, Sobremetal e Passe Final",
          keywords: ["externo", "interno", "sobre", "sobremetal", "allowance", "cantos vivos", "espessura passe final", "sobremetal passe final", "last pass", "avanco passe final"],
          params: [
            { id: "p22-side-out", name: "Perfil: Externo / Direita (Outside)", unit: "Opção de Combo", desc: "Compensa o raio da fresa para fora de vetores fechados (ou à direita de vetores abertos).", keywords: ["outside", "cut side"] },
            { id: "p22-side-in", name: "Perfil: Interno / Esquerda (Inside)", unit: "Opção de Combo", desc: "Compensa o raio para dentro de furos/janelas fechadas (ou à esquerda de abertos).", keywords: ["inside"] },
            { id: "p22-side-along", name: "Perfil: Sobre o Vetor (Along)", unit: "Opção de Combo", desc: "Guia o centro da fresa exatamente em cima do vetor sem compensação lateral.", keywords: ["along"] },
            { id: "p22-allowance", name: "Sobremetal (Allowance)", unit: "±mm / in", desc: "Positivo preserva casca radial para passe posterior de acabamento; negativo cava folga de encaixe.", keywords: ["allowance", "sobremetal"] },
            { id: "p22-sharp", name: "Cantos Vivos (Sharp Corners)", unit: "Checkbox", desc: "Preserva vértices externos vivos sem arredondamento em arco ao contornar cantos.", keywords: ["sharp corners"] },
            { id: "p22-fp-thick", name: "Espessura do Passe Final (Final Pass Thickness)", unit: "Checkbox + mm", desc: "Divide o último passe Z deixando apenas uma fatia fina final para fundo sem rebarbas.", keywords: ["final pass thickness", "last pass"] },
            { id: "p22-fp-allow", name: "Sobremetal do Passe Final (Final Pass Allowance)", unit: "Checkbox + mm", desc: "Reserva sobra radial na parede durante passes de desbaste removendo tudo em um último passe vertical limpo.", keywords: ["final pass allowance", "last pass", "spring pass"] },
            { id: "p22-fp-feed", name: "Avanço do Passe Final (Final Pass Feed Rate)", unit: "Checkbox + mm/min", desc: "Define velocidade XY exclusiva para o passe de limpeza final.", keywords: ["final pass feed rate", "last pass"] }
          ]
        },
        {
          id: "p22-depths-dir",
          title: "Profundidades, Direção e Tolerância",
          keywords: ["profundidade inicial", "profundidade final", "folga de mergulho", "tolerancia", "concordante", "discordante"],
          params: [
            { id: "p22-d-start", name: "Profundidade Inicial (Start Depth)", unit: "mm / in", desc: "Profundidade Z abaixo da superfície onde inicia o corte (ex: fundo de uma cavidade já usinada).", keywords: ["start depth"] },
            { id: "p22-d-finish", name: "Profundidade Final (Finish Depth)", unit: "mm / in", desc: "Cota final abaixo de Z=0 (use a Espessura do Material em recortes passantes).", keywords: ["finish depth"] },
            { id: "p22-d-plunge-clr", name: "Folga de Mergulho (Plunge Clearance)", unit: "mm / in", desc: "Margem acima da Profundidade Inicial onde descida rápida (G0) muda para Avanço de Mergulho (G1).", keywords: ["plunge clearance"] },
            { id: "p22-d-tol", name: "Tolerância (Tolerance)", unit: "mm / in", desc: "Precisão de aproximação em curvas Bézier e arcos durante o offset.", keywords: ["tolerance"] },
            { id: "p22-dir-climb", name: "Direção: Concordante (Climb) vs. Discordante (Conventional)", unit: "ComboBox", desc: "Concordante acompanha rotação (borda mais limpa em madeira dura/acrílico); Discordante empurra contra a rotação (evita puxão em máquinas com folga).", keywords: ["climb", "conventional", "concordante", "discordante"] }
          ]
        },
        {
          id: "p22-leads-ramps",
          title: "Entradas/Saídas (Leads) e Movimentos em Rampa",
          keywords: ["lead in", "lead out", "sem saida", "distancia", "overcut", "angulo de entrada", "arco circular", "raio", "rampa da superficie", "posicao automatica", "espiral", "zig-zag", "suave", "max ramp angle", "zig start height", "ramp feed rate"],
          params: [
            { id: "p22-ld-enable", name: "Adicionar Entradas / Saídas (Add Lead In / Out)", unit: "Checkbox", desc: "Mergulha fora da parede acabada entrando suavemente no contorno para evitar marcas de parada vertical.", keywords: ["lead in", "lead out"] },
            { id: "p22-ld-noleadout", name: "Sem Saída (No Lead Out)", unit: "Checkbox", desc: "Executa apenas entrada lateral retraindo diretamente ao término do laço.", keywords: ["no lead out"] },
            { id: "p22-ld-dist", name: "Distância de Entrada (Distance D)", unit: "mm / in", desc: "Comprimento da trajetória lateral antes de tocar o contorno final.", keywords: ["distance d"] },
            { id: "p22-ld-over", name: "Sobrecorte (Overcut O)", unit: "mm / in", desc: "Avança um pequeno trecho além do ponto inicial em profundidade cheia para eliminar fiapos no encontro.", keywords: ["overcut o"] },
            { id: "p22-ld-linear", name: "Entrada Linear (Ângulo Entrada/Saída) + Rampa da Superfície", unit: "Rádio + ° + Check", desc: "Entra por reta inclinada com opção de descer Z progressivamente ao longo da entrada.", keywords: ["entry angle", "exit angle", "ramp from surface"] },
            { id: "p22-ld-circ", name: "Arco Circular (Raio R) e Posição Automática", unit: "Rádio + mm + Check", desc: "Entra tangencialmente em arco de raio R com escolha automática de pontos médios.", keywords: ["circular arc", "automatic placement"] },
            { id: "p22-rp-enable", name: "Adicionar Rampas (Espiral / Zig-Zag / Suave)", unit: "Checkbox + 3 Rádios", desc: "Penetra em diagonal reduzindo esforço axial: Espiral desce contínuo no contorno; Zig-Zag oscila ida/volta; Suave rampa suavemente.", keywords: ["spiral", "zig-zag", "smooth ramp"] },
            { id: "p22-rp-angle", name: "Ângulo Máx de Rampa (Max Ramp Angle A)", unit: "Graus (°)", desc: "Ângulo máximo permitido na rampa (use 2–10° em madeiras e 1–3° em alumínio).", keywords: ["max ramp angle"] },
            { id: "p22-rp-len", name: "Comp. Máx (L) e Comp. Mín (Lmin) de Rampa", unit: "mm / in", desc: "Restringe comprimento horizontal mínimo e máximo de cada trecho de rampa.", keywords: ["max ramp length", "min ramp length"] },
            { id: "p22-rp-zigs", name: "Altura Inicial Zig (Zig Start Height S)", unit: "mm / in", desc: "Folga acima da superfície do passe onde inicia a descida em zigue-zague.", keywords: ["zig start height"] },
            { id: "p22-rp-feed", name: "Avanço da Rampa (Ramp Feed Rate)", unit: "mm/min", desc: "Velocidade de avanço aplicada especificamente durante o movimento em rampa.", keywords: ["ramp feed rate"] }
          ]
        },
        {
          id: "p22-tabs-seq",
          title: "Pontes, Sequência de Corte e Sobrescritas",
          keywords: ["holding tabs", "pontes", "sequencia de corte", "otimizar", "espiral", "manual", "travar pontos iniciais", "safe z", "home"],
          params: [
            { id: "p22-tb-enable", name: "Adicionar Pontes de Fixação (Holding Tabs 2D / 3D)", unit: "Checkbox + Edição", desc: "Gera e atualiza pontes retangulares (2D) ou rampa triangular (3D) diretamente integradas ao percurso.", keywords: ["holding tabs", "auto add bridges"] },
            { id: "p22-sq-auto", name: "Sequência de Corte: Automática (8 Modos) vs. Manual", unit: "Rádios + Combo", desc: "Otimizar (menor deslocamento), Ordem de Texto, Esq/Dir/Baixo/Cima, Espiral Fora/Dentro ou ordem de seleção Manual.", keywords: ["cut sequence", "optimise", "spiral out"] },
            { id: "p22-sq-lock", name: "Não alterar pontos iniciais dos contornos", unit: "Checkbox", desc: "Mantém intactos os pontos iniciais verdes definidos na Edição de Nós.", keywords: ["lock start points"] },
            { id: "p22-tp-tool", name: "Fresa, Passo Lateral, Passo Vertical, Avanços, RPM e Nº", unit: "Painel Ferramenta", desc: "Permite personalizar parâmetros da fresa apenas para este percurso.", keywords: ["stepover", "stepdown", "tool number"] },
            { id: "p22-tp-safez", name: "Safe Z e Home X / Y / Z", unit: "mm / in", desc: "Alturas de segurança e estacionamento auditadas antes da geração do G-Code.", keywords: ["safe z", "home z"] }
          ]
        }
      ]
    },
    {
      id: "p23-cam-pocket",
      title: "Cavidade 2D (Desbaste / Pocket)",
      lead: "Cada estratégia, ponto inicial, ângulo raster, passe de limpeza de ilhas, stay-down e sobremetal.",
      meta: { menu: "Percursos → Novo Percurso 2D → Cavidade 2D (Desbaste)...", shortcut: "—", dock: "Painel de Percurso" },
      sections: [
        {
          id: "p23-params",
          title: "Parâmetros Individuais de Cavidade 2D",
          keywords: ["cavidade", "pocket", "offset", "raster", "direcao de corte", "ponto inicial", "dentro", "fora", "angulo raster", "limpeza de perfil", "stay-down", "sobremetal", "tolerancia"],
          params: [
            { id: "p23-strat-off", name: "Estratégia: Offset", unit: "Opção de Combo", desc: "Limpa a área por anéis concêntricos acompanhando paredes externas e ilhas internas.", keywords: ["offset pocket"] },
            { id: "p23-strat-ras", name: "Estratégia: Raster", unit: "Opção de Combo", desc: "Limpa a área em faixas lineares paralelas de ida e volta segundo o Ângulo Raster.", keywords: ["raster pocket"] },
            { id: "p23-dir", name: "Direção de Corte", unit: "Concordante / Discordante", desc: "Define o sentido de engajamento da fresa ao redor da cavidade e das ilhas.", keywords: ["cutting direction"] },
            { id: "p23-start", name: "Ponto Inicial (Estratégia Offset)", unit: "Dentro (Centro Fora) / Fora (Borda Dentro)", desc: "Define se os anéis avançam do centro para fora ou da borda para o centro.", keywords: ["start point", "center out"] },
            { id: "p23-angle", name: "Ângulo Raster", unit: "Graus (°)", desc: "Orienta as linhas paralelas (use 0° ou 90° seguindo o veio da madeira).", keywords: ["raster angle"] },
            { id: "p23-cleanup", name: "Passe de Limpeza de Perfil + Avanço Separado", unit: "Checkbox + mm/min", desc: "Contorna toda a parede e ilhas ao final do Raster removendo marcas de retorno.", keywords: ["profile cleanup pass"] },
            { id: "p23-staydown", name: "Manter Ferramenta Baixa (Stay-Down)", unit: "Checkbox", desc: "Liga sub-regiões limpas mantendo a fresa baixa sem subidas desnecessárias ao Safe Z.", keywords: ["keep tool down", "stay-down"] },
            { id: "p23-allow", name: "Sobremetal (Allowance) e Tolerância", unit: "±mm / mm", desc: "Sobremetal radial positivo deixa casca nas paredes para acabamento fino.", keywords: ["pocket allowance", "tolerance"] },
            { id: "p23-depths-ramp", name: "Profundidades, Folga de Mergulho, Rampas, Fresa e Safe Z", unit: "mm / Ferramenta", desc: "Configura múltiplos passes Z, rampa de entrada diagonal e avanços.", keywords: ["pocket depth", "ramps"] }
          ]
        }
      ]
    },
    {
      id: "p24-cam-vcarve",
      title: "Percurso de Entalhe V-Bit",
      lead: "Cada parâmetro de Entalhe V-Bit incluindo Profundidade Inicial, Limite de Profundidade Plana e Inspeção de Vão.",
      meta: { menu: "Percursos → Novo Percurso 2D → Entalhe V-Bit...", shortcut: "—", dock: "Painel de Percurso" },
      sections: [
        {
          id: "p24-params",
          title: "Parâmetros Individuais de Entalhe V-Bit",
          keywords: ["v-bit", "profundidade inicial", "limitar profundidade maxima", "largura maxima do vetor", "profundidade maxima de corte", "tolerancia", "clearance"],
          params: [
            { id: "p24-start", name: "Profundidade Inicial (Start Depth)", unit: "mm / in", desc: "Cota Z inicial abaixo da superfície (útil ao gravar dentro de rebaixos já usinados).", keywords: ["start depth"] },
            { id: "p24-limit", name: "Limitar profundidade máxima de corte (Flat Depth)", unit: "Checkbox + Z Máx + Fresa Reta", desc: "Impede que o cone V-Bit atravesse o fundo da chapa em regiões largas, achatando o fundo.", keywords: ["limit maximum cutting depth", "flat depth"] },
            { id: "p24-maxw", name: "Largura Máxima do Vetor (Inspetor)", unit: "Leitura mm + Atualizar", desc: "Informa o maior vão fechado detectado nos vetores selecionados.", keywords: ["maximum vector width"] },
            { id: "p24-maxd", name: "Profundidade Máxima de Corte (Inspetor)", unit: "Leitura mm", desc: "Calcula automaticamente a profundidade Z máxima resultante para o ângulo da fresa.", keywords: ["maximum cut depth"] },
            { id: "p24-tol-tool", name: "Tolerância, Passo Vertical, Avanços, RPM e Safe Z", unit: "mm / mm/min", desc: "Ajusta resolução do eixo medial Voronoi, múltiplos passes Z e subidas em quinas 3D.", keywords: ["v-carve tolerance", "corner lift"] }
          ]
        }
      ]
    },
    {
      id: "p25-cam-drilling",
      title: "Percurso de Furação 2D",
      lead: "Todos os 4 modos de centro de furação, ciclo pica-pau (Peck Drilling) e ordenação de furos.",
      meta: { menu: "Percursos → Novo Percurso 2D → Percurso de Furação 2D...", shortcut: "—", dock: "Painel de Percurso" },
      sections: [
        {
          id: "p25-params",
          title: "Parâmetros Individuais de Furação 2D",
          keywords: ["furar centro", "vetores circulares", "todos os vetores", "todos os nos", "mergulhos", "peck drilling", "pica-pau", "retracao", "sequencia"],
          params: [
            { id: "p25-mode-circ", name: "Furar no Centro de: Vetores circulares selecionados", unit: "Radio Button", desc: "Detecta apenas centros de círculos ignorando retângulos ou linhas.", keywords: ["selected circular vectors"] },
            { id: "p25-mode-allv", name: "Furar no Centro de: Todos os vetores selecionados", unit: "Radio Button", desc: "Fura no centro geométrico da Bounding Box de qualquer vetor selecionado.", keywords: ["all selected vectors"] },
            { id: "p25-mode-nodes", name: "Furar no Centro de: Todos os nós selecionados", unit: "Radio Button", desc: "Executa um furo em cada vértice/nó dos vetores escolhidos.", keywords: ["all selected nodes"] },
            { id: "p25-mode-tp", name: "Furar no Centro de: Mergulhos de percurso", unit: "Radio Button", desc: "Executa furos piloto exatamente nos pontos de mergulho XY de outro percurso.", keywords: ["toolpath plunges"] },
            { id: "p25-peck", name: "Usar Furação Pica-Pau (Use Peck Drilling)", unit: "Checkbox + Passo / Retração", desc: "Perfura em etapas subindo entre mergulhos para expulsar cavacos e evitar aquecimento.", keywords: ["use peck drilling", "peck drilling", "retract"] },
            { id: "p25-depths-seq", name: "Profundidade Inicial/Final, Avanço Mergulho, RPM, Sequência e Safe Z", unit: "mm / Ordem", desc: "Configura cota final, velocidade axial e ordenação entre furos.", keywords: ["finish depth", "cut sequence"] }
          ]
        }
      ]
    },
    {
      id: "p26-cam-roundover-halftone",
      title: "Roundover 2D e Meio-Tom CNC (Halftone)",
      lead: "Cada controle de arredondamento de bordas e cada parâmetro tonal de pontos/sulcos em Halftone.",
      meta: { menu: "Percursos → Roundover 2D / Bitmap → Meio-Tom CNC...", shortcut: "—", dock: "Painel de Percurso / Configurações" },
      sections: [
        {
          id: "p26-roundover",
          title: "Parâmetros Individuais de Roundover 2D",
          keywords: ["roundover", "lado do vetor", "profundidade automatica", "filete superior", "sobremetal radial", "arco de entrada", "overcut", "cantos vivos"],
          params: [
            { id: "p26-ro-side", name: "Lado do Vetor (Vector Side)", unit: "Externo / Interno", desc: "Arredonda bordas externas da peça ou janelas internas.", keywords: ["vector side"] },
            { id: "p26-ro-auto", name: "Profundidade Automática pela Geometria da Ferramenta", unit: "Checkbox", desc: "Calcula automaticamente a profundidade Z usando Altura de Corte (H) e Raio da fresa.", keywords: ["auto depth"] },
            { id: "p26-ro-fil", name: "Degrau / Filete Superior (Top Fillet / Step)", unit: "mm / in", desc: "Adiciona degrau decorativo sutil acima do raio do quarto de círculo.", keywords: ["top fillet"] },
            { id: "p26-ro-allow", name: "Sobremetal Radial (Radial Allowance)", unit: "mm / in", desc: "Afastamento horizontal da parede para evitar que a ponta guia risque a face lateral.", keywords: ["radial allowance"] },
            { id: "p26-ro-lead", name: "Raio Arco de Entrada e Sobrecorte (Overcut Overlap)", unit: "mm / in", desc: "Arco tangencial de entrada/saída e pequena sobreposição sobre a emenda fechada.", keywords: ["lead arc radius", "overcut overlap"] },
            { id: "p26-ro-sharp", name: "Cantos Externos Vivos (Sharp External Corners)", unit: "Checkbox", desc: "Preserva quinas externas vivas ao redor de cantos retos.", keywords: ["sharp external corners"] }
          ]
        },
        {
          id: "p26-halftone",
          title: "Parâmetros Individuais de Meio-Tom CNC (Halftone)",
          keywords: ["halftone", "grid dots", "staggered dots", "linear grooves", "sine wave", "passo", "amostra", "periodo", "tamanho min", "tamanho max", "pular abaixo", "gamma", "inverter", "area ponderada", "bidirecional", "modular z"],
          params: [
            { id: "p26-ht-src", name: "Fonte e Recorte por Vetor (+ Margem de Fronteira)", unit: "Ativa / Mesclada + mm", desc: "Lê luminância da imagem permitindo confinar os pontos dentro de vetores com margem.", keywords: ["boundary margin"] },
            { id: "p26-ht-pat", name: "Padrão (4 Topologias)", unit: "Pontos Grade | Alternados | Sulcos Lineares | Onda Senoidal", desc: "Pontos furam cavidades cônicas V-Bit; Sulcos e Onda Senoidal esculpem canais contínuos variáveis.", keywords: ["grid dots", "staggered dots", "linear grooves", "sine wave"] },
            { id: "p26-ht-geom", name: "Ângulo, Passo/Espaçamento, Passo de Amostra e Período da Onda", unit: "±180° / mm", desc: "Controla inclinação, distância entre fileiras, resolução ao longo do sulco e comprimento da senoide.", keywords: ["pitch", "sample step", "wave period"] },
            { id: "p26-ht-sizes", name: "Tam. Mínimo, Tam. Máximo, Pular Abaixo de e Gamma", unit: "mm / 0,20–3,00", desc: "Define largura mínima/máxima do ponto, omite brancos abaixo do mínimo e ajusta contraste Gamma.", keywords: ["min size", "max size", "skip below", "gamma"] },
            { id: "p26-ht-tone", name: "Inverter Tom, Pontos Ponderados por Área e Pré-Suavizar", unit: "3 Checkboxes", desc: "Inverte claro/escuro (tinta branca em fundo escuro), calcula áreas fotográficas fiéis e reduz ruído.", keywords: ["invert tone", "area-weighted", "pre-smooth"] },
            { id: "p26-ht-motion", name: "Zig-Zag Bidirecional, Subir Z no Branco, Modular Z e Passo Vertical", unit: "4 Checkboxes", desc: "Alterna sentido dos sulcos para cortar o tempo pela metade, retrai sobre fundos brancos e respeita Stepdown.", keywords: ["bidirectional", "lift z on white", "modulate z"] }
          ]
        }
      ]
    }
  ]
});
