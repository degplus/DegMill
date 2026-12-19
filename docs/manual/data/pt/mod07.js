registerDegMillManualModule("pt", {
  id: "mod-7-simpost",
  num: "07",
  title: "Simulação, Pós-Processador e Referência",
  pages: [
    {
      id: "p30-simulation",
      title: "Simulação Sólida 3D (Dexel)",
      lead: "Cada escopo de simulação, qualidade Dexel, controle de reprodução, remoção de sobras e extração de relevo.",
      meta: { menu: "Percursos → Simulação → ...", shortcut: "Alt+1 .. Alt+6", dock: "SimulationDialog & SimulationControlWidget" },
      sections: [
        {
          id: "p30-params",
          title: "Controles Individuais de Simulação e Viewport 3D",
          keywords: ["modelo inteiro", "dentro vetor selecionado", "topo do bloco", "base do bloco", "rapida", "padrao", "alta definicao", "custom", "alt+1", "alt+2", "alt+3", "alt+4", "alt+5", "alt+6", "sobra", "criar relevo"],
          params: [
            { id: "p30-scope", name: "Escopo do Bloco: Modelo Inteiro vs. Dentro do Vetor Selecionado", unit: "2 Radio Buttons", desc: "Simula toda a chapa ou concentra resolução de voxels apenas dentro de um vetor fechado.", keywords: ["whole model", "inside selected vector"] },
            { id: "p30-zbounds", name: "Altura Topo do Bloco e Base do Bloco", unit: "mm / in", desc: "Limites verticais Z da caixa simulada conforme Configuração do Material.", keywords: ["top of block", "bottom of block"] },
            { id: "p30-res-fast", name: "Resolução: Rápida (~0,250 mm)", unit: "Radio Button", desc: "Malha rápida ideal para checagem instantânea de colisão ou folgas.", keywords: ["fast voxel"] },
            { id: "p30-res-std", name: "Resolução: Padrão (~0,124 mm)", unit: "Radio Button", desc: "Qualidade equilibrada recomendada para rotina diária em marcenaria CNC.", keywords: ["standard voxel"] },
            { id: "p30-res-high", name: "Resolução: Alta Definição (~0,062 mm) e Customizada", unit: "2 Rádios", desc: "Grade fina que revela detalhes nítidos de V-Bit e relevos 3D (Custom permite passo manual).", keywords: ["high detail", "custom"] },
            { id: "p30-sim-anim", name: "Simular Percurso (Animado)", unit: "Alt+1", desc: "Executa animação ao vivo com Play/Pausa, Passo, linha do tempo e controle de Velocidade.", keywords: ["alt+1", "animated"] },
            { id: "p30-sim-fast", name: "Simular Percurso (Rápido)", unit: "Alt+2", desc: "Gera imediatamente o bloco final usinado em threads paralelas.", keywords: ["alt+2"] },
            { id: "p30-sim-all", name: "Simular Todos os Percursos / Selecionar Percursos...", unit: "Alt+3 / Menu", desc: "Roda sequencialmente toda a fila habilitada ou permite escolher percursos específicos.", keywords: ["alt+3", "simulate all"] },
            { id: "p30-sim-rst", name: "Reiniciar Simulação / Excluir Simulação", unit: "Alt+4 / Alt+5", desc: "Restaura bloco bruto original (Alt+4) ou limpa memória da simulação (Alt+5).", keywords: ["alt+4", "alt+5"] },
            { id: "p30-waste", name: "Excluir Material Residual (Delete Waste Material)", unit: "Alt+6", desc: "Clique em sobras/retalhos soltos após cortes passantes na Vista 3D para descartá-los visualmente.", keywords: ["delete waste", "alt+6"] },
            { id: "p30-create-rel", name: "Criar Relevo a partir da Simulação", unit: "Percursos → Simulação", desc: "Captura o bloco simulado como uma nova camada de relevo 3D editável.", keywords: ["create relief from simulation"] }
          ]
        }
      ]
    },
    {
      id: "p31-postp-safety",
      title: "Salvar Percursos, Pós-Processadores (.degpost) e Segurança CNC",
      lead: "Cada opção de salvamento, comando M7/M8/G4/M0/G64, todos os 12 .degpost nativos, placeholders JSON e auditoria.",
      meta: { menu: "Percursos → Salvar Percursos (G-Code)...", shortcut: "Ctrl+T", dock: "SaveToolpathsDialog" },
      sections: [
        {
          id: "p31-save-opts",
          title: "Controles Individuais de Salvar Percursos (Ctrl+T)",
          keywords: ["arquivos separados", "anexar detalhes", "home move", "spool", "m7", "m8", "g4", "m0", "g64", "formato maquina", "verificacao seguranca"],
          params: [
            { id: "p31-lists", name: "Lista Disponíveis ↔ Percursos para Salvar", unit: "Transferência e Ordem", desc: "Seleciona quais percursos entram no arquivo e define a ordem de troca ATC.", keywords: ["toolpaths to save"] },
            { id: "p31-sep", name: "Salvar percursos em arquivos separados", unit: "Checkbox", desc: "Exporta um arquivo G-Code por percurso (ideal para máquinas sem trocador automático ATC).", keywords: ["separate files"] },
            { id: "p31-app", name: "Anexar detalhes do percurso ao nome do arquivo", unit: "Checkbox", desc: "Inclui nome da fresa/estratégia no arquivo salvo.", keywords: ["append details"] },
            { id: "p31-home", name: "Adicionar movimento Home ao final do arquivo", unit: "Checkbox", desc: "Insere retorno rápido para Home X/Y/Z antes de encerrar (M30/M2).", keywords: ["home move"] },
            { id: "p31-m7", name: "Ativar Ar / Névoa (M7)", unit: "Checkbox", desc: "Insere M7 após ligar o spindle e M9 no encerramento.", keywords: ["m7", "mist"] },
            { id: "p31-m8", name: "Ativar Refrigeração Líquida (M8)", unit: "Checkbox", desc: "Insere M8 após ligar o spindle e M9 no encerramento.", keywords: ["m8", "flood coolant"] },
            { id: "p31-g4", name: "Espera de Partida do Spindle (G4)", unit: "Checkbox + Segundos", desc: "Adiciona pausa G4 para dar tempo do spindle atingir RPM nominal antes do corte.", keywords: ["g4", "spindle dwell"] },
            { id: "p31-m0", name: "Pausar na Troca de Ferramenta (M0)", unit: "Checkbox", desc: "Insere pausa M0 para troca manual segura de fresa.", keywords: ["m0", "tool change pause"] },
            { id: "p31-g64", name: "Velocidade Constante (G64)", unit: "Checkbox", desc: "Ativa modo G64 suavizando transições de cantos em relevos 3D densos (LinuxCNC/Mach3).", keywords: ["g64", "constant velocity"] },
            { id: "p31-fmt", name: "Formato do Arquivo de Máquina (.degpost) e Pasta de Saída", unit: "Dropdown + Pasta", desc: "Seleciona a controladora CNC alvo e o diretório de destino.", keywords: ["machine file format", "spool directory"] }
          ]
        },
        {
          id: "p31-degpost",
          title: "Todos os 12 Perfis .degpost e Placeholders JSON",
          keywords: ["degpost", "grbl", "mach3", "linuxcnc", "syntec", "tap", "ngc", "nc", "gcode", "program_name", "material_x", "safe_z", "home_z", "max_depth"],
          body: `
            <div class="table-wrap"><table class="manual-table">
              <thead><tr><th>Arquivo (<code>postp/</code>)</th><th>Extensão</th><th>Unidade</th><th>Arcos (G2/G3)</th><th>Troca ATC</th></tr></thead>
              <tbody>
                <tr><td><code>GCode_Arcs_mm.degpost</code></td><td><code>.tap</code></td><td>mm</td><td>Sim</td><td>Não</td></tr>
                <tr><td><code>GCode_NoArcs_mm.degpost</code></td><td><code>.tap</code></td><td>mm</td><td>Linear</td><td>Não</td></tr>
                <tr><td><code>GRBL_Arcs_mm.degpost</code></td><td><code>.gcode</code></td><td>mm</td><td>Sim</td><td>Não</td></tr>
                <tr><td><code>GRBL_NoArcs_mm.degpost</code></td><td><code>.gcode</code></td><td>mm</td><td>Linear</td><td>Não</td></tr>
                <tr><td><code>LinuxCNC_Arcs_mm.degpost</code></td><td><code>.ngc</code></td><td>mm</td><td>Sim</td><td>Sim</td></tr>
                <tr><td><code>LinuxCNC_NoArcs_mm.degpost</code></td><td><code>.ngc</code></td><td>mm</td><td>Linear</td><td>Sim</td></tr>
                <tr><td><code>Mach3_Arcs_mm.degpost</code></td><td><code>.tap</code></td><td>mm</td><td>Sim</td><td>Não</td></tr>
                <tr><td><code>Mach3_NoArcs_mm.degpost</code></td><td><code>.tap</code></td><td>mm</td><td>Linear</td><td>Não</td></tr>
                <tr><td><code>Mach3_ATC_Arcs_mm.degpost</code></td><td><code>.tap</code></td><td>mm</td><td>Sim</td><td>Sim</td></tr>
                <tr><td><code>Mach3_ATC_NoArcs_mm.degpost</code></td><td><code>.tap</code></td><td>mm</td><td>Linear</td><td>Sim</td></tr>
                <tr><td><code>Syntec_ATC_Arcs_mm.degpost</code></td><td><code>.nc</code></td><td>mm</td><td>Sim</td><td>Sim</td></tr>
                <tr><td><code>Syntec_ATC_NoArcs_mm.degpost</code></td><td><code>.nc</code></td><td>mm</td><td>Linear</td><td>Sim</td></tr>
              </tbody>
            </table></div>
            <p><strong>Placeholders JSON:</strong> <code>[PROGRAM_NAME]</code>, <code>[MATERIAL_X]</code>, <code>[MATERIAL_Y]</code>, <code>[MATERIAL_Z]</code>, <code>[T]</code>, <code>[TOOL_NAME]</code>, <code>[TOOL_DESCRIPTION]</code>, <code>[S]</code>, <code>[X]</code>, <code>[Y]</code>, <code>[Z]</code>, <code>[I]</code>, <code>[J]</code>, <code>[F]</code>, <code>[SAFE_Z]</code>, <code>[HOME_Z]</code>, <code>[MAX_DEPTH]</code>.</p>
            <div class="callout callout-safety">
              <span class="callout-title">Segurança CNC e Isenção de Garantia (GNU GPL v3 Seções 15 e 16)</span>
              <p>O DegMill é fornecido COMO ESTÁ, sem garantias. Sempre confira a Auditoria Pré-Exportação, valide o Z-Zero físico, verifique grampos abaixo do Safe Z e faça um teste no ar (air cut) antes de usinar.</p>
            </div>
          `
        }
      ]
    },
    {
      id: "p32-files-print",
      title: "Arquivos, Importação de Vetores e Impressão PDF 1:1",
      lead: "Todos os formatos compatíveis, opções do VectorImportDialog, interoperabilidade com arquivos legados .art / .rlf e mosaico PDF 1:1.",
      meta: { menu: "Arquivo → Abrir / Importar / Imprimir / Exportar PDF...", shortcut: "Ctrl+O / Ctrl+P", dock: "VectorImportDialog & PrintOptionsDialog" },
      sections: [
        {
          id: "p32-import",
          title: "Diálogo Importar Vetores (DXF / SVG) e Formatos",
          keywords: ["unidade importacao", "96 dpi", "72 dpi", "escala", "posicionamento", "manter camadas", "camada ativa", "auto-join", "deg", "stl", "step", "iges", "art", "rlf"],
          params: [
            { id: "p32-vi-unit", name: "Unidade de Importação", unit: "mm / in / cm / 96 DPI / 72 DPI / Bruta", desc: "Interpreta pixels SVG viewBox (96 DPI web / 72 DPI impressão) ou unidades DXF.", keywords: ["96 dpi", "72 dpi"] },
            { id: "p32-vi-scale", name: "Modo de Escala: 1:1 Original vs. Ajustar ao Modelo", unit: "Botões", desc: "Mantém medidas físicas 1:1 exatas ou escala proporcionalmente ao bloco.", keywords: ["1:1 original", "fit to model"] },
            { id: "p32-vi-place", name: "Posicionamento: Centro / Origem (0,0) / Coords do Arquivo", unit: "Controle Segmentado", desc: "Posiciona no centro do modelo, na origem (0,0) ou nas coordenadas CAD originais.", keywords: ["file coords", "placement"] },
            { id: "p32-vi-layers", name: "Camadas: Manter Camadas do Arquivo vs. Camada Ativa", unit: "Controle Segmentado", desc: "Preserva a árvore de camadas do DXF/SVG ou unifica na camada atual.", keywords: ["keep file layers"] },
            { id: "p32-vi-join", name: "Unir segmentos conectados automaticamente (0,01 mm)", unit: "Checkbox", desc: "Solda pontas abertas de DXF separadas por até 0,01 mm formando contornos fechados usináveis.", keywords: ["auto-join"] }
          ],
          body: "<p>Formatos compatíveis: Nativo <code>.deg</code>; 2D <code>.dxf</code>, <code>.svg</code>; Imagens <code>.png</code>, <code>.jpg</code>, <code>.bmp</code>, <code>.tif</code>, <code>.webp</code> (+ exportação PNG 16-bit de altura); 3D <code>.stl</code>, <code>.obj</code>, <code>.igs/.iges</code>, <code>.step/.stp</code>; Templates <code>.degtpl</code>, <code>.json</code>; leitura de arquivos legados <code>.art</code> / <code>.rlf</code>.</p>"
        },
        {
          id: "p32-legacy-interop",
          title: "Importação de Arquivos Legados (.art / .rlf — Somente Leitura)",
          keywords: ["art", "rlf", "legacy", "legado", "interoperability", "interoperabilidade", "interoperabilidad", "migration", "migracao", "migracion", "read-only", "somente leitura", "solo lectura", "legacy art import assistant", "deg", "double-click", "duplo clique", "doble clic", "legacy toolpath reference", "auto-fill", "preenchimento automatico", "autocompletar", "create as", "select linked vectors", "copy summary"],
          intro: "A interoperabilidade em modo somente leitura permite abrir e resgatar projetos próprios antigos da oficina sem precisar redesenhar peças do zero.",
          params: [
            { id: "p32-leg-art", name: "Importação de Projetos Legados .art (Somente Leitura)", unit: "Arquivo → Abrir / Arrastar", desc: "Recupera vetores 2D, camadas de relevo 3D e dimensões base de arquivos .art legados para migração limpa ao formato nativo .deg.", keywords: ["art", "legado", "migracao", "somente leitura"] },
            { id: "p32-leg-rlf", name: "Importação de Relevos 3D Legados .rlf (Somente Leitura)", unit: "Relevo → Importar .rlf...", desc: "Carrega relevos heightfield avulsos .rlf diretamente na pilha de camadas Frente/Verso do DegMill para escultura, composição e usinagem 3D.", keywords: ["rlf", "legado", "interoperabilidade"] },
            { id: "p32-leg-assist", name: "Assistente de Importação .art (Legacy .art Import Assistant)", unit: "Editar → Preferências", desc: "Fluxo guiado opcional exibido ao abrir arquivos .art para conferir contornos extraídos, alinhamento de camadas e escala antes de prosseguir.", keywords: ["legacy art import assistant", "art"] },
            { id: "p32-leg-tp-ref", name: "Referência de Percurso Legado (Duplo Clique na Lista de Percursos)", unit: "Janela Não-Modal (READ-ONLY)", desc: "Percursos importados de .art entram como referência READ-ONLY (bloqueados de simulação Dexel e exportação G-Code por segurança CNC). Dar duplo clique em um percurso legado na lista abre Legacy Toolpath Reference com 4 cards: Legacy Operation, Tool Specification (tipo, diâmetro, passo vertical/lateral, RPM, avanços), Cutting Parameters (profundidades, Safe Z, Home Z, sobremetal, rampas, pontes, pica-pau, limites) e Linked Vectors.", keywords: ["duplo clique", "double-click", "legacy toolpath reference", "read-only"] },
            { id: "p32-leg-autofill", name: "Criar Como (Create As) e Preenchimento Automático (Auto-Fill Toolpath Panel)", unit: "Combo + Botão Principal", desc: "Escolha a estratégia nativa de destino (já pré-selecionada entre 2D Profile, 2D Pocket, V-Bit Carving, 2D Drilling, 3D Machine Relief, 3D Z-Level Roughing, 3D Feature Machining ou 2D Edge Roundover) e clique em Auto-Fill Toolpath Panel para selecionar os vetores vinculados automaticamente, preencher todo o ToolpathSettingsDock, buscar fresa compatível na Tool Database SQLite (ou avisar para clicar em Select... na barra de status) e deixar pronto para revisar e clicar em Calcular Agora.", keywords: ["preenchimento automatico", "auto-fill", "create as"] },
            { id: "p32-leg-selvec", name: "Selecionar Vetores Vinculados (Select Linked Vectors)", unit: "Botão de Ação", desc: "Seleciona na Vista 2D os vetores associados àquela operação legada, reexibindo automaticamente camadas que estejam ocultas.", keywords: ["select linked vectors", "vetores vinculados"] },
            { id: "p32-leg-copy", name: "Copiar Resumo (Copy Summary)", unit: "Botão de Ação", desc: "Copia um resumo completo e estruturado dos parâmetros lidos do percurso legado para a área de transferência para consulta na oficina.", keywords: ["copy summary", "copiar resumo"] },
            { id: "p32-leg-workflow", name: "Fluxo Recomendado de Migração (Conferir → Salvar como .deg)", unit: "Boa Prática Somente Leitura", desc: "Como a leitura .art/.rlf visa interoperabilidade somente leitura sem promessa de cobertura de 100% dos recursos proprietários históricos, confira vetores, altura Z do relevo e Z-Zero e salve em seguida como .deg nativo.", keywords: ["deg", "migracao", "interoperabilidade", "somente leitura"] }
          ]
        },
        {
          id: "p32-print",
          title: "Controles de Imprimir e Exportar PDF (Ctrl+P)",
          keywords: ["desenho vetorial 2d", "borda do material", "camada bitmap", "percursos 2d", "legenda", "captura 3d", "resumo", "modo cliente", "escala real 1:1", "sobreposicao", "marcas de corte", "papel", "margens"],
          params: [
            { id: "p32-pr-vec", name: "Conteúdo: Desenho Vetorial 2D (+ Cores, Borda do Material, Bitmaps)", unit: "Checkbox + Subopções", desc: "Imprime geometria 2D, cores ou preto puro, borda/eixos do bloco e camadas bitmap.", keywords: ["2d vector drawing"] },
            { id: "p32-pr-tp", name: "Conteúdo: Sobreposição de Percursos 2D (+ Legenda de Cores)", unit: "Checkbox + Subopção", desc: "Desenha percursos calculados 2D acompanhados de quadro legenda automático.", keywords: ["toolpaths overlay"] },
            { id: "p32-pr-3d", name: "Conteúdo: Captura do Modelo 3D (Vista Atual)", unit: "Checkbox", desc: "Captura o ângulo atual da Viewport3D renderizado sobre papel branco garantido.", keywords: ["3d model snapshot"] },
            { id: "p32-pr-sum", name: "Conteúdo: Folha de Resumo (+ Modo Cliente)", unit: "Checkbox + Subopção", desc: "Gera tabela de bloco/Z-Zero/percursos; Modo Cliente oculta RPM, avanços e tempos internos para orçamento.", keywords: ["client mode", "summary sheet"] },
            { id: "p32-pr-scale", name: "Modo de Escala 2D: Ajustar à Página vs. Escala Real 1:1 (Mosaico)", unit: "Combo", desc: "Imprime em folha única ou divide gabaritos grandes em múltiplas folhas exatas 1:1.", keywords: ["real scale 1:1"] },
            { id: "p32-pr-tile", name: "Sobreposição de Mosaico e Marcas de Corte / Alinhamento", unit: "mm + Checkbox", desc: "Adiciona abas de colagem e cruzes de registro entre folhas.", keywords: ["tile overlap", "crop marks"] },
            { id: "p32-pr-page", name: "Papel (A4/A3/Carta), Orientação, Margens (5/10/15 mm) e Metadados", unit: "Configuração Página", desc: "Define tamanho da folha, margens, Título do Documento, Cliente e Notas de Oficina.", keywords: ["a4", "letter", "margins"] }
          ]
        }
      ]
    },
    {
      id: "p33-shortcuts-troubleshoot",
      title: "Atalhos de Teclado e Solução de Problemas",
      lead: "Tabela oficial de atalhos do AppSettings, correções OpenGL/Wayland e envio padronizado de relatórios de bug.",
      meta: { menu: "Ajuda → Manual do Usuário / Reportar Bug...", shortcut: "F1", dock: "Preferências / Ajuda" },
      sections: [
        {
          id: "p33-shortcuts",
          title: "Referência Completa de Atalhos Padrão",
          keywords: ["atalhos", "shortcuts", "ctrl+n", "ctrl+z", "f2", "f3", "f4", "f5", "f6", "f7", "f9", "f12", "alt+1", "ctrl+t", "ctrl+d"],
          body: `
            <div class="table-wrap"><table class="manual-table">
              <thead><tr><th>Categoria</th><th>Atalho</th><th>Comando</th></tr></thead>
              <tbody>
                <tr><td>Arquivo e Ajuda</td><td><kbd>Ctrl+N</kbd> / <kbd>Ctrl+O</kbd> / <kbd>Ctrl+S</kbd> / <kbd>Ctrl+Shift+S</kbd> / <kbd>Ctrl+P</kbd> / <kbd>Ctrl+Q</kbd> / <kbd>F1</kbd></td><td>Novo Modelo, Abrir, Salvar, Salvar Como, Imprimir, Sair, Manual</td></tr>
                <tr><td>Editar</td><td><kbd>Ctrl+Z</kbd> / <kbd>Ctrl+Y</kbd> (<kbd>Ctrl+Shift+Z</kbd>) / <kbd>Ctrl+X</kbd> / <kbd>Ctrl+C</kbd> / <kbd>Ctrl+V</kbd> / <kbd>Del</kbd> / <kbd>Ctrl+A</kbd> / <kbd>Ctrl+G</kbd> / <kbd>Ctrl+U</kbd> / <kbd>Ctrl+Shift+P</kbd></td><td>Desfazer, Refazer, Recortar, Copiar, Colar, Excluir, Selecionar Tudo, Agrupar, Desagrupar, Preferências</td></tr>
                <tr><td>Visualizar e Snap</td><td><kbd>F2</kbd> / <kbd>F3</kbd> / <kbd>F4</kbd> / <kbd>F5</kbd> / <kbd>F6</kbd> / <kbd>F7</kbd> / <kbd>F</kbd> / <kbd>Ctrl+B</kbd></td><td>Vista 2D, Vista 3D, Lado a Lado, Snap, Eixos 2D, Origem 3D, Ajustar Bloco, Mostrar Pontes</td></tr>
                <tr><td>Câmera 3D</td><td><kbd>Ctrl+8</kbd>/<kbd>2</kbd>/<kbd>5</kbd>/<kbd>0</kbd>/<kbd>4</kbd>/<kbd>6</kbd> e <kbd>Ctrl+1</kbd>/<kbd>3</kbd>/<kbd>7</kbd>/<kbd>9</kbd></td><td>Topo, Base, Frente, Trás, Esquerda, Direita e 4 Vistas Isométricas</td></tr>
                <tr><td>Vetores</td><td><kbd>Shift+Q</kbd> Linha, <kbd>Q</kbd> Polilinha, <kbd>Shift+B</kbd> Bézier, <kbd>Shift+A</kbd> Arco, <kbd>Shift+R</kbd> Retângulo, <kbd>Shift+C</kbd> Círculo, <kbd>Shift+E</kbd> Elipse, <kbd>T</kbd> Transformar, <kbd>N</kbd> Nós, <kbd>Shift+O</kbd> Offset, <kbd>Shift+X</kbd> Aparar, <kbd>Shift+S</kbd> Fatiar, <kbd>F9</kbd> Centralizar, <kbd>Shift+F9</kbd> Âncora</td><td>Criação, edição e alinhamento 2D</td></tr>
                <tr><td>NodeEdit2D</td><td><kbd>S</kbd> Suave, <kbd>K</kbd> Canto, <kbd>Y</kbd> Simétrico, <kbd>L</kbd>/<kbd>A</kbd>/<kbd>B</kbd> Linha/Arco/Bézier, <kbd>I</kbd> Inserir, <kbd>P</kbd> Ponto Inicial, <kbd>C</kbd> Cortar, <kbd>R</kbd> Remover Trecho, <kbd>D</kbd> Excluir</td><td>Ativos dentro da Edição de Nós (<kbd>N</kbd>)</td></tr>
                <tr><td>Relevo e Escultura</td><td><kbd>F12</kbd> Editor de Formas, <kbd>Shift+Del</kbd> Zerar Relevo, <kbd>[</kbd> / <kbd>]</kbd> Raio do Pincel - / +</td><td>Modelagem 3D e tamanho do pincel</td></tr>
                <tr><td>Percursos e Sim</td><td><kbd>Z</kbd> Material, <kbd>Ctrl+D</kbd> Banco Ferramentas, <kbd>Ctrl+T</kbd> Salvar G-Code, <kbd>Ctrl+Shift+R</kbd> Recalcular, <kbd>Alt+1..6</kbd> Simulação</td><td>Material, Fresas, G-Code e Dexel</td></tr>
              </tbody>
            </table></div>
          `
        },
        {
          id: "p33-troubleshoot",
          title: "Solução de Problemas e Relato de Bugs",
          keywords: ["opengl", "wayland", "xcb", "bloqueio seguranca", "bug report"],
          body: `
            <ul>
              <li><strong>Viewport 3D em branco no Linux Wayland:</strong> Execute com <code>QT_QPA_PLATFORM=xcb</code> para compatibilidade OpenGL XWayland.</li>
              <li><strong>Bloqueio de Segurança na Exportação:</strong> Clique com botão direito no percurso e execute <strong>Recalcular Percurso</strong> (<kbd>Ctrl+Shift+R</kbd>) após editar vetores ou relevos vinculados.</li>
              <li><strong>Ajuda → Reportar um Bug...:</strong> Abre o formulário YAML oficial no GitHub já preenchido com versão, SO, versão Qt e placa OpenGL.</li>
            </ul>
          `
        }
      ]
    }
  ]
});
