registerDegMillManualModule("pt", {
  id: "mod-6-cam3d",
  num: "06",
  title: "CAM 3D e Produção",
  pages: [
    {
      id: "p27-cam-roughing",
      title: "Desbaste 3D (Z-Level)",
      lead: "Cada controle de cálculo de fatias, área de usinagem, sobremetal, ângulo raster e passe de perfil.",
      meta: { menu: "Percursos → Novo Percurso 3D → Desbaste 3D (Z-Level)...", shortcut: "—", dock: "Painel de Percurso" },
      sections: [
        {
          id: "p27-params",
          title: "Parâmetros Individuais de Desbaste 3D",
          keywords: ["relevo todo", "vetor selecionado", "fronteira automatica", "limites do modelo", "start z", "sobremetal", "ultima camada z", "fatias", "offset", "raster", "passe de perfil"],
          params: [
            { id: "p27-stats", name: "Estatísticas do Relevo (Espessura, ZMax, ZMin)", unit: "Somente Leitura", desc: "Mostra o intervalo Z total do relevo composto antes de configurar as fatias.", keywords: ["zmax", "zmin"] },
            { id: "p27-area", name: "Área de Usinagem (Machining Area)", unit: "Relevo Todo / Vetor Selecionado / Fronteira Automática", desc: "Restringe a remoção ao bloco inteiro, dentro de vetor fechado ou na silhueta automática do relevo.", keywords: ["whole relief", "automatic boundary"] },
            { id: "p27-area-off", name: "Offset de Fronteira da Área", unit: "mm / in", desc: "Alarga ou retrai horizontalmente o limite em torno da silhueta.", keywords: ["boundary offset"] },
            { id: "p27-limits", name: "Usar Limites do Modelo (Use Model Limits)", unit: "Checkbox", desc: "Trava Start Z e Última Camada Z automaticamente nos extremos Z reais do relevo.", keywords: ["use model limits"] },
            { id: "p27-startz", name: "Z Inicial / Superfície (Start Z)", unit: "mm / in", desc: "Altitude superior onde inicia a primeira fatia horizontal.", keywords: ["start z"] },
            { id: "p27-allow", name: "Sobremetal (Finishing Skin / Allowance)", unit: "mm / in", desc: "Pele positiva de material preservada acima da superfície para o acabamento esférico posterior.", keywords: ["roughing allowance", "skin"] },
            { id: "p27-lastz", name: "Última Camada Z e Contagem/Espessura de Fatias", unit: "mm + Fatias", desc: "Cota Z mais profunda do desbaste mostrando quantas fatias Z serão geradas.", keywords: ["last z layer", "number of slices"] },
            { id: "p27-strat-off", name: "Estratégia: Offset (+ Concordante/Discordante e Fora/Dentro)", unit: "Rádio + Opções", desc: "Limpa cada nível Z em anéis concêntricos ao redor das ilhas de relevo.", keywords: ["offset roughing"] },
            { id: "p27-strat-ras", name: "Estratégia: Raster (+ Ângulo e Passe de Perfil: Nenhum/Primeiro/Último)", unit: "Rádio + ° + Opções", desc: "Varre em linhas paralelas adicionando opcionalmente um contorno limpo antes ou depois.", keywords: ["raster angle", "profile pass", "first", "last"] },
            { id: "p27-ramps-tool", name: "Rampas, Ferramenta e Safe Z / Home", unit: "Controles", desc: "Adiciona descida diagonal em rampa, sobrescritas da fresa e folgas Z.", keywords: ["roughing ramps"] }
          ]
        }
      ]
    },
    {
      id: "p28-cam-finishing",
      title: "Acabamento 3D (Relevo)",
      lead: "Cada controle de seleção de área, offset/direção de fronteira, estratégia Raster/Offset e conexão contínua Stay-Down.",
      meta: { menu: "Percursos → Novo Percurso 3D → Acabamento 3D (Relevo)...", shortcut: "—", dock: "Painel de Percurso" },
      sections: [
        {
          id: "p28-params",
          title: "Parâmetros Individuais de Acabamento 3D",
          keywords: ["relevo todo", "vetores selecionados", "fronteira automatica", "dentro vetor", "fora vetor", "boundary offset", "encolher", "expandir", "raster", "offset", "stay-down", "sobremetal", "stepover"],
          params: [
            { id: "p28-area", name: "Área (Area)", unit: "Relevo Todo / Vetores Selecionados / Fronteira Auto", desc: "Usina o bloco inteiro ou confina dentro/fora de vetores fechados ou fronteira automática.", keywords: ["whole relief", "selected vectors"] },
            { id: "p28-bnd-off", name: "Offset de Fronteira e Direção (Encolher / Expandir)", unit: "mm + Inward / Outward", desc: "Expande ou contrai o limite (ajuste pelo raio da fresa esférica para descer totalmente pelas laterais verticais).", keywords: ["boundary offset", "inward", "outward"] },
            { id: "p28-strat-ras", name: "Estratégia: Raster (+ Ângulo °)", unit: "Combo + Graus", desc: "Varredura paralela contínua orientada no ângulo do veio da madeira.", keywords: ["raster angle", "3d raster"] },
            { id: "p28-strat-off", name: "Estratégia: Offset (+ Concordante/Discordante e Dentro/Fora)", unit: "Combo + Rádios", desc: "Espirais concêntricas suaves ideais para medalhões redondos.", keywords: ["3d offset"] },
            { id: "p28-staydown", name: "Usar conexões suaves sem retração (Stay-Down)", unit: "Checkbox", desc: "Conecta passes vizinhos pela superfície evitando subidas/descidas bruscas no relevo.", keywords: ["stay-down"] },
            { id: "p28-allow", name: "Sobremetal (Allowance) e Passo Lateral (Stepover)", unit: "mm + % (típ. 6–12%)", desc: "Offset acima do relevo combinado a Passo Lateral fino definindo a lisura final da escultura.", keywords: ["stepover", "allowance"] }
          ]
        }
      ]
    },
    {
      id: "p29-cam-feature-templates",
      title: "Feature / Marchetaria, Templates e Resumo Cinemático",
      lead: "Cada parâmetro de Usinagem de Feature/Inlay, passes Z múltiplos, Templates (.degtpl), Lote e Relatório Cinemático.",
      meta: { menu: "Percursos → Feature / Templates / Lote / Resumo", shortcut: "—", dock: "Painel / ToolpathSummaryDialog" },
      sections: [
        {
          id: "p29-feature",
          title: "Controles Individuais de Feature / Marchetaria (Inlay)",
          keywords: ["feature positiva", "feature negativa", "linha central", "borda superior", "borda inferior", "sharpen", "overcut distance", "multiple z passes", "drop tool", "project tool", "stay-down"],
          params: [
            { id: "p29-ft-type", name: "Tipo de Feature (Positive / Negative / Centerline)", unit: "3 Rádios", desc: "Encaixe macho saliente (Positiva), cavidade receptora fêmea (Negativa) ou sulco central 3D.", keywords: ["positive feature", "negative feature", "centerline"] },
            { id: "p29-ft-edge", name: "Vetor na Borda Superior vs. Inferior + Afiar Topo/Base", unit: "2 Rádios + 2 Checks", desc: "Alinha vetor na crista ou raiz da parede elevando V-Bits nos vértices internos/externos.", keywords: ["top edge", "bottom edge", "sharpen"] },
            { id: "p29-ft-posopts", name: "Sobremetal Feature, Limpar Ilhas Internas e Regra de Área", unit: "mm + Check + 2 Rádios", desc: "Define folga e escolhe margem constante ou vetor externo como limite.", keywords: ["clear internal islands", "feature allowance"] },
            { id: "p29-ft-cutmode", name: "Somente Perfil vs. Desbaste (Offset / Raster + Ângulo)", unit: "Rádios + °", desc: "Contorna somente a borda ou desbasta toda a região ao redor da feature.", keywords: ["profile only", "roughing"] },
            { id: "p29-ft-overcut", name: "Distância Sobrecorte (Overcut), Sobremetal Parede e Múltiplos Passes Z", unit: "mm + Lista Z", desc: "Regula folga de encaixe macho/fêmea e passos verticais lineares ou manuais.", keywords: ["overcut distance", "multiple z passes"] },
            { id: "p29-ft-proj", name: "Soltar Ferramenta vs. Projetar no Relevo, Direção, Tolerância e Stay-Down", unit: "2 Rádios + Controles", desc: "Projeta a trajetória sobre relevo 3D subjacente com ligação contínua.", keywords: ["drop tool", "project tool"] }
          ]
        },
        {
          id: "p29-tpl-sum",
          title: "Templates (.degtpl), Cálculo em Lote e Diálogo de Resumo",
          keywords: ["salvar template", "carregar template", "degtpl", "lote", "rapid rate", "scale multiplier", "accel limits", "resumo"],
          params: [
            { id: "p29-tpl", name: "Carregar / Salvar Percursos como Template (.degtpl)", unit: ".degtpl / .json", desc: "Reutiliza receitas completas CAM com vinculação de fresas entre projetos.", keywords: ["degtpl", "template"] },
            { id: "p29-batch", name: "Calcular Percursos em Lote...", unit: "Menu Percursos", desc: "Recalcula sequencialmente todos os percursos pendentes ou desatualizados.", keywords: ["batch calculate"] },
            { id: "p29-sum-ctrl", name: "Resumo: Avanço Rápido, Multiplicador, Limites Aceleração e Escopo", unit: "Diálogo + TXT/PDF", desc: "Calcula comprimentos e tempos reais por aceleração X/Y/Z com exportação .txt e PDF.", keywords: ["scale multiplier", "accel limits", "summary"] }
          ]
        }
      ]
    }
  ]
});
