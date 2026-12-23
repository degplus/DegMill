registerDegMillManualModule("pt", {
  id: "mod-1-start",
  num: "01",
  title: "Primeiros Passos e Workspace",
  pages: [
    {
      id: "p01-install",
      title: "Instalação e Primeiro Uso",
      lead: "Requisitos de sistema, verificação SHA-256 e primeiro uso no Linux, Windows e macOS.",
      meta: { menu: "Instalador Externo", shortcut: "—", dock: "Aplicativo Desktop" },
      sections: [
        {
          id: "p01-requirements",
          title: "Requisitos de Hardware e Sistema",
          keywords: ["requisitos", "opengl", "ram", "cpu", "openmp", "requirements"],
          params: [
            { id: "p01-req-os", name: "Sistema Operacional", unit: "Desktop 64-bit", desc: "Exige Linux 64-bit (glibc 2.35+), Windows 10/11 64-bit ou macOS 13+ (Apple Silicon — Experimental / Testado pela Comunidade). Funciona 100% offline sem conta em nuvem.", keywords: ["linux", "windows", "macos"] },
            { id: "p01-req-cpu", name: "Processador (CPU)", unit: "x86_64 / ARM64", desc: "CPU multi-core recomendada para geração CAM, relevo e simulação sólida Dexel paralelos em OpenMP.", keywords: ["cpu", "openmp"] },
            { id: "p01-req-ram", name: "Memória (RAM)", unit: "4 GB mín / 8+ GB rec", desc: "Matrizes 3D densas e simulação Dexel em Alta Definição aproveitam diretamente 8–16 GB de RAM.", keywords: ["ram", "memory"] },
            { id: "p01-req-gpu", name: "Gráficos (GPU)", unit: "OpenGL 2.1 / 3.3+", desc: "Aceleração de hardware OpenGL obrigatória para a viewport interativa 3D e simulação.", keywords: ["opengl", "gpu"] }
          ]
        },
        {
          id: "p01-platforms",
          title: "Verificação de Soma SHA-256 e Notas por Sistema",
          keywords: ["sha256", "smartscreen", "gatekeeper", "deb", "apt", "xattr"],
          body: `
            <pre><code># Verificação SHA-256 no Linux / macOS
sha256sum -c SHA256SUMS.txt --ignore-missing

# Verificação SHA-256 no Windows PowerShell
Get-FileHash DegMill-1.0.1-windows-x64-setup.exe -Algorithm SHA256</code></pre>
            <ul>
              <li><strong>Linux:</strong> Instale pelo repositório APT assinado (<code>sudo apt install degmill</code>) ou pacote <code>.deb</code> avulso, execute o <code>.AppImage</code> universal (qualquer distro; marque como executável e abra), ou extraia o pacote portátil <code>.tar.gz</code> (opcional <code>./install-desktop.sh</code> para atalho e associação de arquivos <code>.deg</code>).</li>
              <li><strong>Windows:</strong> Execute o instalador guiado <code>-setup.exe</code> (cria atalhos no Menu Iniciar/Área de Trabalho e associa arquivos <code>.deg</code>) ou extraia o <code>.zip</code> portátil. Builds GPL comunitários sem certificado EV comercial podem exibir <em>"O Windows protegeu o computador"</em> no SmartScreen: confira o SHA-256 e clique em <strong>Mais informações → Executar assim mesmo</strong>.</li>
              <li><strong>macOS Gatekeeper:</strong> (Experimental / Testado pela Comunidade — compilado e validado em CI.) Na primeira abertura de um <code>.app</code> sem notarização, use Control+clique → <strong>Abrir</strong>, ou limpe a quarentena após conferir SHA-256: <code>xattr -dr com.apple.quarantine DegMill.app</code>.</li>
            </ul>
          `
        }
      ]
    },
    {
      id: "p02-workspace",
      title: "Viewports, Câmera 3D e Docas",
      lead: "Cada comando individual de alternância de vista, câmera 3D, sobreposição visual e layout de área de trabalho.",
      meta: { menu: "Visualizar / Janela", shortcut: "F2 / F3 / F4", dock: "Janela Principal e Docas" },
      sections: [
        {
          id: "p02-views",
          title: "Controles de Viewport e Zoom",
          keywords: ["visualizar", "vista 2d", "vista 3d", "lado a lado", "ajustar", "zoom"],
          params: [
            { id: "p02-v-2d", name: "Vista 2D", unit: "F2", desc: "Alterna a área principal para o canvas ortográfico 2D de desenho vetorial e bitmaps.", keywords: ["2d view", "f2"] },
            { id: "p02-v-3d", name: "Vista 3D", unit: "F3", desc: "Alterna para a viewport OpenGL 3D de relevos, percursos e simulação sólida.", keywords: ["3d view", "f3"] },
            { id: "p02-v-split", name: "Dividir Lado a Lado (Side-by-Side)", unit: "F4", desc: "Exibe vistas 2D e 3D lado a lado simultaneamente sem reinicializar o contexto OpenGL.", keywords: ["side by side", "f4"] },
            { id: "p02-v-fit", name: "Ajustar ao Bloco (Fit View to Stock)", unit: "F", desc: "Enquadra exatamente o bloco do material na viewport ativa.", keywords: ["fit view", "stock", "f"] },
            { id: "p02-v-fitvec", name: "Ajustar Vista a Todos os Vetores", unit: "Visualizar → Zoom", desc: "Enquadra todos os vetores do projeto mesmo quando posicionados fora da chapa.", keywords: ["fit vectors"] },
            { id: "p02-v-zoom1to1", name: "Zoom 1:1 (Escala Real)", unit: "Barra / Visualizar", desc: "Exibe o canvas 2D na escala física real 1:1 calibrada pelo DPI da tela.", keywords: ["zoom 1:1"] },
            { id: "p02-v-zoomsel", name: "Zoom nos Vetores Selecionados", unit: "Barra / Visualizar", desc: "Centraliza e aproxima a viewport na caixa delimitadora da seleção atual.", keywords: ["zoom selection"] }
          ]
        },
        {
          id: "p02-overlays",
          title: "Alternadores Individuais de Visibilidade 2D e 3D",
          keywords: ["grade", "guias", "reguas", "snap", "origem", "plano zero", "bloco", "rapidos", "cortes", "espectro"],
          params: [
            { id: "p02-ov-snap", name: "Object Snap (O-Snap)", unit: "F5", desc: "Ativa ou desativa atração magnética do cursor a extremidades, meios, centros e linhas guia.", keywords: ["snap", "f5"] },
            { id: "p02-ov-orig2d", name: "Mostrar Origem / Eixos Cartesianos (2D)", unit: "F6", desc: "Exibe linhas vermelha +X e verde +Y cruzando em X=0, Y=0 na vista 2D.", keywords: ["origin 2d", "f6"] },
            { id: "p02-ov-orig3d", name: "Mostrar Origem 3D", unit: "F7", desc: "Exibe o trípode XYZ na cena 3D OpenGL.", keywords: ["origin 3d", "f7"] },
            { id: "p02-ov-grid", name: "Mostrar Grade (Grid)", unit: "Menu Visualizar", desc: "Alterna a grade milimetrada/adaptativa de fundo na vista 2D.", keywords: ["grid"] },
            { id: "p02-ov-guides", name: "Mostrar Linhas Guia", unit: "Menu Visualizar", desc: "Exibe ou oculta guias horizontais e verticais puxadas das réguas.", keywords: ["guidelines"] },
            { id: "p02-ov-dir", name: "Mostrar Direção dos Vetores", unit: "Menu Visualizar", desc: "Desenha setas direcionais sobre contornos 2D para conferir sentido horário vs. anti-horário.", keywords: ["vector direction"] },
            { id: "p02-ov-relief2d", name: "Prévia de Profundidade do Relevo (2D)", unit: "Barra / Visualizar", desc: "Renderiza sombreamento grayscale do relevo 3D por baixo dos vetores na vista 2D.", keywords: ["relief depth preview"] },
            { id: "p02-ov-bridges", name: "Mostrar Pontes / Abas (Tabs)", unit: "Ctrl+B", desc: "Exibe marcadores das pontes de fixação sobre os vetores 2D.", keywords: ["ctrl+b", "bridges"] },
            { id: "p02-ov-zeroplane", name: "Mostrar Plano Zero (3D)", unit: "Barra 3D / Visualizar", desc: "Exibe plano translúcido de referência Z=0 na vista 3D.", keywords: ["zero plane"] },
            { id: "p02-ov-stock", name: "Mostrar Bloco Bruto (Stock Block)", unit: "Barra 3D / Visualizar", desc: "Exibe caixa em aramado representando a espessura física da Configuração do Material.", keywords: ["stock block"] },
            { id: "p02-ov-vec3d", name: "Mostrar Vetores 3D", unit: "Barra 3D / Visualizar", desc: "Projeta os vetores 2D sobre a vista 3D para conferir alinhamento com o relevo.", keywords: ["vectors 3d"] },
            { id: "p02-ov-rapids", name: "Mostrar Movimentos Rápidos (G0)", unit: "Desenho de Percursos", desc: "Exibe deslocamentos rápidos G0 sem corte em Azul Royal (#0033D9).", keywords: ["g0", "rapids", "azul royal"] },
            { id: "p02-ov-feeds", name: "Mostrar Movimentos de Corte (G1)", unit: "Desenho de Percursos", desc: "Exibe trajetórias de usinagem e mergulhos coloridos pela estratégia.", keywords: ["g1", "feeds"] },
            { id: "p02-ov-tp-arrows", name: "Mostrar Setas de Direção do Percurso", unit: "Desenho de Percursos", desc: "Desenha chevrons direcionais nos percursos 2D para validar corte Concordante/Discordante.", keywords: ["toolpath direction"] },
            { id: "p02-ov-spectrum", name: "Análise por Espectro de Altura", unit: "Barra 3D / Visualizar", desc: "Aplica mapa de cores térmicas arco-íris conforme altitude Z para inspecionar cristas e vales.", keywords: ["height spectrum"] }
          ]
        },
        {
          id: "p02-camera-docks",
          title: "Câmera 3D e Gerenciamento de Docas",
          keywords: ["camera", "topo", "isometrica", "assistente", "configuracoes", "percursos", "layout"],
          params: [
            { id: "p02-cam-ortho", name: "Vistas Ortográficas", unit: "Ctrl+8/2/5/0/4/6", desc: "Alinha câmera 3D estritamente ao Topo Z+ (Ctrl+8), Base Z- (Ctrl+2), Frente Y- (Ctrl+5), Trás Y+ (Ctrl+0), Esquerda X- (Ctrl+4) e Direita X+ (Ctrl+6).", keywords: ["ctrl+8", "topo", "frente"] },
            { id: "p02-cam-iso", name: "Vistas Isométricas", unit: "Ctrl+1/3/7/9", desc: "Alinha às 4 perspectivas isométricas: Frente-Esquerda SW (Ctrl+1), Frente-Direita SE (Ctrl+3), Trás-Esquerda NW (Ctrl+7) e Trás-Direita NE (Ctrl+9).", keywords: ["isometric", "ctrl+1"] },
            { id: "p02-dock-toggle", name: "Alternar Docas do Workspace", unit: "Menu Janela", desc: "Exibe ou oculta Assistente, Configurações da Ferramenta, Percursos, Camadas de Vetores, Camadas de Relevo e Camadas de Bitmap.", keywords: ["assistant", "tool settings", "toolpaths"] },
            { id: "p02-layout-save", name: "Salvar / Carregar / Redefinir Layout", unit: "degmill_layout.json", desc: "Grava posição das docas em JSON, recarrega arranjos salvos ou restaura layout padrão.", keywords: ["save workspace layout", "reset workspace layout"] },
            { id: "p02-theme-toggle", name: "Seletor Dark Studio / Tema Claro", unit: "Botão na Barra", desc: "Alterna interface, réguas, barras e docas entre Dark Studio e Tema Claro em menos de 50 ms.", keywords: ["theme", "dark", "light"] }
          ]
        }
      ]
    },
    {
      id: "p03-preferences",
      title: "Referência de Preferências (Cada Controle)",
      lead: "Cada configuração individual dentro de Editar → Preferências... nas 6 abas.",
      meta: { menu: "Editar → Preferências...", shortcut: "Ctrl+Shift+P", dock: "PreferencesDialog" },
      sections: [
        {
          id: "p03-tab-general",
          title: "Aba 1 — Geral e Unidades",
          keywords: ["unidades", "importacao", "projetos recentes", "legado art", "editor de formas", "idioma"],
          params: [
            { id: "p03-display-units", name: "Unidades de Exibição (2D, CAM, Ferramentas e Relevo)", unit: "Milímetros (mm) / Polegadas (in)", desc: "Define precisão exibida (3 casas em mm, 4 em in). Cálculos internos sempre operam canonicamente em mm.", keywords: ["display units", "mm", "inches"] },
            { id: "p03-default-import-unit", name: "Unidade Padrão DXF / SVG (quando não especificada)", unit: "Milímetros / Polegadas", desc: "Escala física padrão ao importar arquivos DXF ou SVG sem unidade explícita.", keywords: ["default dxf", "svg unit"] },
            { id: "p03-max-recent", name: "Limite de Projetos Recentes", unit: "Spinbox Inteiro", desc: "Quantidade máxima de projetos .deg recentes na tela inicial e em Arquivo → Abrir Recente.", keywords: ["recent projects limit"] },
            { id: "p03-legacy-art", name: "Habilitar Assistente de Importação Legada .art", unit: "Checkbox", desc: "Exibe guia interativo de associação de vetores/camadas ao abrir contêineres legados .art.", keywords: ["legacy art assistant"] },
            { id: "p03-dblclick-f12", name: "Duplo clique em vetor fechado abre Editor de Formas (F12)", unit: "Checkbox (Padrão: Ligado)", desc: "Permite abrir Editor de Formas (F12) ao dar duplo clique em vetor fechado no modo Selecionar.", keywords: ["double-click", "shape editor"] },
            { id: "p03-language", name: "Idioma da Interface", unit: "en_US / pt_BR / es_ES", desc: "Escolhe idioma após reiniciar. Exportações (G-Code, DXF, SVG, STL, OBJ) sempre usam ponto decimal (.).", keywords: ["interface language", "idioma"] }
          ]
        },
        {
          id: "p03-tab-canvas",
          title: "Aba 2 — Canvas 2D e Snap",
          keywords: ["snap", "hit-test", "pontos finais", "pontos medios", "centros", "linhas guia", "nudge", "grid"],
          params: [
            { id: "p03-snap-tol", name: "Tolerância de Snap e Hit-Test (px)", unit: "6 – 16 px", desc: "Raio de captura em tela para clicar traços/nós e atrair o cursor.", keywords: ["snap tolerance", "hit-test"] },
            { id: "p03-snap-end", name: "Pontos Finais (Nós / Endpoints)", unit: "Checkbox", desc: "Ativa atração magnética aos vértices iniciais, finais e intermediários.", keywords: ["endpoints"] },
            { id: "p03-snap-mid", name: "Pontos Médios (Midpoints)", unit: "Checkbox", desc: "Ativa atração ao ponto central exato dos segmentos.", keywords: ["midpoints"] },
            { id: "p03-snap-cen", name: "Centros e Origem", unit: "Checkbox", desc: "Ativa atração aos centros de arcos/caixas delimitadoras e origem (0,0).", keywords: ["centers"] },
            { id: "p03-snap-gui", name: "Linhas Guia e Eixos", unit: "Checkbox", desc: "Ativa atração sobre linhas guia das réguas e eixos cartesianos.", keywords: ["guidelines", "axes"] },
            { id: "p03-nudge-mode", name: "Modo de Deslocamento pelas Setas (Arrow Key Nudge)", unit: "Passo Físico Fixo / Relativo ao Zoom", desc: "Escolhe entre passo fixo em mm/in ou passo dinâmico por pixels da tela.", keywords: ["nudge mode"] },
            { id: "p03-nudge-steps", name: "Passos Normal / Fino (Ctrl/Alt) / Grosso (Shift)", unit: "mm / px", desc: "Define distância exata ao pressionar setas simples, com Ctrl/Alt ou com Shift.", keywords: ["fine step", "coarse step"] },
            { id: "p03-grid-spacing", name: "Espaçamento do Grid 2D", unit: "Auto / 1 mm / 5 mm / 10 mm", desc: "Seleciona grade adaptativa ao zoom ou passo físico fixo.", keywords: ["grid spacing"] }
          ]
        },
        {
          id: "p03-tab-backup-3d",
          title: "Abas 3 e 4 — Backup/Desfazer e Vista 3D/Simulação",
          keywords: ["autosave", "desfazer", "export settings", "material 3d", "qualidade simulacao", "sculpt display", "openmp"],
          params: [
            { id: "p03-autosave", name: "Intervalo de Auto-Salvamento (Auto-Save)", unit: "Desligado / 2 / 5 / 10 min", desc: "Salva rascunhos de recuperação em AppDataLocation/autosave removendo-os após salvamento ou saída normal.", keywords: ["auto-save"] },
            { id: "p03-vec-undo", name: "Máx. Passos Desfazer Vetores 2D", unit: "Inteiro", desc: "Profundidade máxima do histórico Undo/Redo vetorial.", keywords: ["vector undo"] },
            { id: "p03-rel-undo", name: "Máx. Passos Desfazer Relevo 3D", unit: "Inteiro", desc: "Profundidade máxima de snapshots 3D em memória RAM.", keywords: ["relief undo"] },
            { id: "p03-settings-json", name: "Exportar / Importar Configurações (JSON)", unit: ".json", desc: "Backup e restauração portável de todas as Preferências.", keywords: ["export settings", "json"] },
            { id: "p03-3d-mat", name: "Material 3D Padrão", unit: "5 Shaders", desc: "Madeira Clara (Pinho/MDF), Ouro/Latão, Prata CAD, Resina/Cera ou Espectro de Altura.", keywords: ["3d material preset"] },
            { id: "p03-sim-qual", name: "Qualidade Padrão de Simulação", unit: "Rápida ~0,250 / Padrão ~0,124 / Alta ~0,062 mm", desc: "Densidade padrão de voxels Dexel ao iniciar simulações 3D.", keywords: ["default simulation quality"] },
            { id: "p03-sculpt-disp", name: "Exibição Padrão de Escultura (Sculpt Display)", unit: "Nativo 1:1 / 1024px / 512px", desc: "Subamostragem visual para escultura fluida a 60 Hz; cálculos sempre rodam em 1:1.", keywords: ["sculpt display"] },
            { id: "p03-omp-threads", name: "Threads OpenMP da CPU", unit: "Auto / Explícito N", desc: "Controla paralelismo entre núcleos em CAM, relevos e Dexel.", keywords: ["openmp", "threads"] }
          ]
        },
        {
          id: "p03-tab-cam-keys",
          title: "Abas 5 e 6 — CAM/Pós-Processador e Atalhos",
          keywords: ["safe z", "home z", "rapid rate", "aceleracao", "look-ahead", "pos-processador", "seguranca", "m7", "m8", "g4", "m0", "g64", "atalhos"],
          params: [
            { id: "p03-def-safez", name: "Z de Segurança Padrão (Default Safe Z)", unit: "mm / in", desc: "Plano de folga rápido preenchido em novos percursos.", keywords: ["default safe z"] },
            { id: "p03-def-homez", name: "Z Inicial Padrão (Default Home Z)", unit: "mm / in", desc: "Altura inicial/estacionamento padrão em novos percursos.", keywords: ["default home z"] },
            { id: "p03-def-rapid", name: "Avanço Rápido (Resumo)", unit: "mm/min", desc: "Velocidade G0 considerada nos cálculos de tempo do Resumo de Percursos.", keywords: ["rapid rate"] },
            { id: "p03-kinematic-chk", name: "Limites de Aceleração da Máquina (Look-Ahead)", unit: "Checkbox + Acel X/Y/Z", desc: "Aplica aceleração real por eixo e look-ahead de curvas nas estimativas cinemáticas.", keywords: ["acceleration limits", "look-ahead"] },
            { id: "p03-def-post", name: "Pós-Processador Padrão", unit: "Lembrar Último / .degpost Fixo", desc: "Pré-seleciona sua controladora padrão na tela Salvar Percursos.", keywords: ["default post-processor"] },
            { id: "p03-gcode-dir", name: "Política de Pasta de G-Code", unit: "Lembrar última / Pasta Fixa", desc: "Define se abre a última pasta usada ou sempre uma pasta fixa de produção.", keywords: ["folder policy"] },
            { id: "p03-safety-mode", name: "Verificação de Segurança Pré-Exportação", unit: "Smart Warning / Bloqueio Estrito / Desligado", desc: "Audita percursos desatualizados ou violações de cota Z antes de exportar G-code.", keywords: ["pre-export safety check"] },
            { id: "p03-def-save-opts", name: "Opções Padrão de Salvamento (Separados / Detalhes / Home)", unit: "3 Checkboxes", desc: "Inicializa divisão de arquivos por ferramenta, sufixos descritivos e movimento Home final.", keywords: ["separate files", "append details", "home move"] },
            { id: "p03-def-mach-ctrl", name: "Controles Padrão de Máquina (M7 / M8 / G4 / M0 / G64)", unit: "5 Chaves", desc: "Padrões iniciais para Ar/Névoa (M7), Fluido (M8), Espera Spindle (G4), Pausa Troca (M0) e Velocidade Constante (G64).", keywords: ["m7", "m8", "g4", "m0", "g64"] },
            { id: "p03-key-bindings", name: "Editor de Atalhos de Teclado", unit: "Categoria + Filtro + Atribuir", desc: "Personaliza atalhos nos contextos Global, NodeEdit2D e Sculpt3D com proteção contra conflitos.", keywords: ["keyboard shortcuts", "atalhos"] }
          ]
        }
      ]
    }
  ]
});
