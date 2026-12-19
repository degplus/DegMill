registerDegMillManualModule("pt", {
  id: "mod-3-vectors",
  num: "03",
  title: "CAD Vetorial 2D e Edição",
  pages: [
    {
      id: "p07-primitives-text",
      title: "Primitivas Geométricas e Vetor de Texto",
      lead: "Cada parâmetro de criação para Linhas, Polilinhas, Béziers, Arcos, Retângulos, Círculos, Elipses, Polígonos, Estrelas e Texto.",
      meta: { menu: "Vetores → Criar → ...", shortcut: "Shift+Q / Q / Shift+R / Shift+C...", dock: "Configurações da Ferramenta" },
      sections: [
        {
          id: "p07-prim",
          title: "Parâmetros Individuais das Primitivas 2D",
          keywords: ["linha", "polilinha", "bezier", "arco", "retangulo", "circulo", "elipse", "poligono", "estrela"],
          params: [
            { id: "p07-line-xy", name: "Linha Única: X/Y Início/Fim, Comprimento, Ângulo", unit: "Shift+Q", desc: "Cria segmento reto de 2 nós por coordenadas cartesianas ou comprimento e ângulo polar.", keywords: ["single line", "shift+q"] },
            { id: "p07-poly", name: "Polilinha: Próximo Ponto X / Y", unit: "Q", desc: "Adiciona vértices lineares sequenciais por clique ou coordenadas exatas.", keywords: ["polyline", "q"] },
            { id: "p07-bez", name: "Curva Bézier", unit: "Shift+B", desc: "Traça splines Bézier cúbicas suaves diretamente no canvas.", keywords: ["bezier", "shift+b"] },
            { id: "p07-arc-3pt", name: "Arco: 3 Pontos (Início, Fim, No Arco)", unit: "Shift+A", desc: "Constrói arco circular passando por três pontos clicados.", keywords: ["arc 3 points"] },
            { id: "p07-arc-cen", name: "Arco: Centro X/Y, Raio, Ângulo Inicial/Final", unit: "Shift+A", desc: "Constrói arco exato por centro, raio e ângulos inicial/final.", keywords: ["start angle", "end angle"] },
            { id: "p07-rect-wh", name: "Retângulo: Largura, Altura, Centro X/Y, Raio de Canto", unit: "Shift+R", desc: "Gera retângulos com cantos arredondados positivos ou côncavos negativos.", keywords: ["rectangle", "corner radius", "shift+r"] },
            { id: "p07-circ", name: "Círculo: Raio, Diâmetro, Centro X/Y", unit: "Shift+C", desc: "Cria círculos fechados definidos simetricamente por Raio ou Diâmetro.", keywords: ["circle", "diameter", "shift+c"] },
            { id: "p07-ellip", name: "Elipse: Raio X (Maior), Raio Y (Menor), Centro X/Y, Ângulo Rotação", unit: "Shift+E", desc: "Cria elipses fechadas com raios independentes e inclinação.", keywords: ["ellipse", "radius x", "shift+e"] },
            { id: "p07-poly-sides", name: "Polígono: Número de Lados, Raio, Centro X/Y, Ângulo", unit: "Menu Criar", desc: "Gera polígonos regulares fechados de N lados.", keywords: ["polygon", "number of sides"] },
            { id: "p07-star-pts", name: "Estrela: Pontas, Raio Externo, Raio Interno, Centro X/Y, Ângulo", unit: "Menu Criar", desc: "Gera estrelas paramétricas definidas por número de pontas e razão radial.", keywords: ["star", "outer radius", "inner radius"] }
          ]
        },
        {
          id: "p07-text",
          title: "Parâmetros Individuais de Vetor de Texto",
          keywords: ["texto", "ttf", "truetype", "hershey", "negrito", "italico", "altura", "tracking", "origem"],
          params: [
            { id: "p07-txt-str", name: "Texto", unit: "Caixa de Texto", desc: "Texto multilinha convertido em curvas vetoriais editáveis ao clicar em Aplicar.", keywords: ["text input"] },
            { id: "p07-txt-ftype", name: "Tipo de Fonte", unit: "TrueType / Hershey Linha Única", desc: "Escolhe fontes preenchidas TrueType (V-Bit / Cavidade) ou fontes Hershey de traço único (gravação rápida Sobre o Vetor).", keywords: ["hershey", "truetype"] },
            { id: "p07-txt-fam", name: "Família TTF / Negrito / Itálico", unit: "Seletor + Checkboxes", desc: "Escolhe a família tipográfica instalada e estilos Negrito / Itálico.", keywords: ["bold", "italic"] },
            { id: "p07-txt-height", name: "Altura", unit: "mm / in", desc: "Altura física das letras maiúsculas.", keywords: ["text height"] },
            { id: "p07-txt-track", name: "Espaçamento (Tracking)", unit: "% / mm", desc: "Ajusta distância horizontal entre caracteres.", keywords: ["tracking"] },
            { id: "p07-txt-orig", name: "Origem X / Y", unit: "mm / in", desc: "Define âncora de posição X/Y com prévia tracejada ao vivo.", keywords: ["origin x", "origin y"] }
          ]
        }
      ]
    },
    {
      id: "p08-transform-align",
      title: "Transformar, Alinhar Vetores e Espelhar Vetores",
      lead: "Cada parâmetro de Transformar (T), todos os 9 comandos individuais de Alinhar Vetores e todas as 11 opções de Espelhar Vetores.",
      meta: { menu: "Vetores → Transformar / Alinhar / Espelhar", shortcut: "T / F9 / Shift+F9", dock: "Configurações da Ferramenta" },
      sections: [
        {
          id: "p08-transform",
          title: "Transformar e Inspetor da Seleção (T)",
          keywords: ["transformar", "x", "y", "largura", "altura", "proporcao", "angulo", "pivo"],
          params: [
            { id: "p08-tr-xy", name: "Posição X / Y", unit: "mm / in", desc: "Move a seleção posicionando o centro da Bounding Box combinada nas coordenadas X/Y.", keywords: ["position x", "bbox center"] },
            { id: "p08-tr-wh", name: "Largura / Altura", unit: "mm / in", desc: "Redimensiona a seleção nos eixos horizontal e vertical.", keywords: ["width", "height"] },
            { id: "p08-tr-aspect", name: "Manter Proporção (Aspect Ratio)", unit: "Checkbox", desc: "Trava escala proporcional entre Largura e Altura.", keywords: ["maintain aspect ratio"] },
            { id: "p08-tr-rot", name: "Ângulo / Pivô X / Pivô Y", unit: "° + mm", desc: "Rotaciona ao redor do centro ou de coordenadas de pivô customizadas.", keywords: ["angle", "pivot x"] }
          ]
        },
        {
          id: "p08-align",
          title: "Alinhar Vetores (Todos os 9 Comandos Individuais)",
          keywords: ["alinhar a esquerda", "centro horizontal", "alinhar a direita", "alinhar ao topo", "centro vertical", "alinhar a base", "mutuo", "ancora", "centralizar no modelo", "f9", "shift+f9"],
          params: [
            { id: "p08-al-left", name: "Alinhar à Esquerda (Align Left)", unit: "Vetores → Alinhar", desc: "Alinha a borda esquerda dos vetores selecionados pela borda esquerda da âncora (último selecionado).", keywords: ["align left", "alinhar a esquerda"] },
            { id: "p08-al-hcen", name: "Alinhar Centro Horizontal", unit: "Vetores → Alinhar", desc: "Alinha os centros horizontais X dos vetores ao centro X do vetor âncora.", keywords: ["align horizontal center"] },
            { id: "p08-al-right", name: "Alinhar à Direita (Align Right)", unit: "Vetores → Alinhar", desc: "Alinha a borda direita dos vetores selecionados pela borda direita da âncora.", keywords: ["align right", "alinhar a direita"] },
            { id: "p08-al-top", name: "Alinhar ao Topo (Align Top)", unit: "Vetores → Alinhar", desc: "Alinha a extremidade superior pela borda superior da âncora.", keywords: ["align top"] },
            { id: "p08-al-vcen", name: "Alinhar Centro Vertical", unit: "Vetores → Alinhar", desc: "Alinha os centros verticais Y dos vetores ao centro Y da âncora.", keywords: ["align vertical center"] },
            { id: "p08-al-bot", name: "Alinhar à Base (Align Bottom)", unit: "Vetores → Alinhar", desc: "Alinha a borda inferior pela borda inferior da âncora.", keywords: ["align bottom"] },
            { id: "p08-al-mutual", name: "Alinhar ao Centro (Mútuo / Combinado)", unit: "Vetores → Alinhar", desc: "Exige ≥3 vetores: mantém a última âncora imóvel e translada os demais juntos como uma caixa única rígida até o centro da âncora.", keywords: ["mutual", "combined"] },
            { id: "p08-al-anchor", name: "Alinhar ao Centro da Âncora (Último Selecionado)", unit: "Shift+F9", desc: "Centraliza cada vetor individualmente sobre o centro do último vetor âncora selecionado.", keywords: ["shift+f9", "align to anchor"] },
            { id: "p08-al-model", name: "Centralizar no Modelo (Center in Model)", unit: "F9", desc: "Move a seleção para que o centro de sua Bounding Box combinada coincida com o centro do bloco.", keywords: ["f9", "center in model"] }
          ]
        },
        {
          id: "p08-mirror",
          title: "Espelhar Vetores (Todos os 11 Comandos e Opções)",
          keywords: ["espelhar topo", "espelhar centro", "espelhar base", "espelhar esquerda", "espelhar direita", "sobre modelo", "linha selecionada", "copiar originais", "unir espelhados"],
          params: [
            { id: "p08-mir-top", name: "Espelhar pelo Topo (Mirror Over Top)", unit: "Menu / Painel", desc: "Inverte verticalmente os vetores usando a borda superior da seleção como eixo.", keywords: ["mirror top"] },
            { id: "p08-mir-cv", name: "Espelhar pelo Centro (V)", unit: "Menu / Painel", desc: "Inverte verticalmente no próprio lugar ao redor do centro horizontal.", keywords: ["mirror center v"] },
            { id: "p08-mir-bot", name: "Espelhar pela Base (Mirror Over Bottom)", unit: "Menu / Painel", desc: "Inverte verticalmente usando a borda inferior como eixo.", keywords: ["mirror bottom"] },
            { id: "p08-mir-left", name: "Espelhar pela Esquerda (Mirror Over Left)", unit: "Menu / Painel", desc: "Inverte horizontalmente usando a borda esquerda como eixo.", keywords: ["mirror left"] },
            { id: "p08-mir-ch", name: "Espelhar pelo Centro (H)", unit: "Menu / Painel", desc: "Inverte horizontalmente no próprio lugar ao redor do centro vertical.", keywords: ["mirror center h"] },
            { id: "p08-mir-right", name: "Espelhar pela Direita (Mirror Over Right)", unit: "Menu / Painel", desc: "Inverte horizontalmente usando a borda direita como eixo.", keywords: ["mirror right"] },
            { id: "p08-mir-modh", name: "Espelhar no Modelo (H)", unit: "Menu / Painel", desc: "Espelha horizontalmente em relação ao eixo central X do modelo.", keywords: ["across model h"] },
            { id: "p08-mir-modv", name: "Espelhar no Modelo (V)", unit: "Menu / Painel", desc: "Espelha verticalmente em relação ao eixo central Y do modelo.", keywords: ["across model v"] },
            { id: "p08-mir-line", name: "Sobre Linha Selecionada (Across Selected Line)", unit: "Painel", desc: "Espelha os vetores usando a última linha guia de 2 pontos selecionada como eixo arbitrário.", keywords: ["across selected line"] },
            { id: "p08-mir-copy", name: "Copiar vetores originais (Ctrl)", unit: "Checkbox", desc: "Mantém os vetores originais criando cópias espelhadas (também alternado ao segurar Ctrl).", keywords: ["copy original vectors"] },
            { id: "p08-mir-join", name: "Unir vetores espelhados (Join mirrored vectors)", unit: "Checkbox", desc: "Solda automaticamente nós coincidentes entre original e cópia espelhada formando um contorno fechado.", keywords: ["join mirrored vectors"] }
          ]
        }
      ]
    },
    {
      id: "p09-node-bridges",
      title: "Edição de Nós (N) e Pontes de Fixação (Tabs)",
      lead: "Cada atalho de Edição de Nós (S/K/Y/L/A/B/I/P/C/R/D), campo de coordenada e controle das Pontes de Fixação.",
      meta: { menu: "Vetores → Edição de Nós / Pontes", shortcut: "N", dock: "Configurações da Ferramenta" },
      sections: [
        {
          id: "p09-nodes",
          title: "Controles Individuais de Edição de Nós (N)",
          keywords: ["no", "suave", "canto", "cuspide", "simetrico", "trecho", "ponto inicial", "cortar vetor", "inserir", "remover trecho", "excluir no"],
          params: [
            { id: "p09-n-xy", name: "Nó # / X / Y", unit: "SpinBoxes (mm)", desc: "Exibe o índice do nó ativo e move o vértice exatamente para as coordenadas X/Y.", keywords: ["node x", "node y"] },
            { id: "p09-n-s", name: "Nó Suave (Smooth Node)", unit: "S", desc: "Converte o vértice em continuidade tangente suave C1 entre os segmentos vizinhos.", keywords: ["smooth", "s"] },
            { id: "p09-n-k", name: "Nó de Canto / Cúspide (Corner)", unit: "K", desc: "Desvincula as alças Bézier para formar quinas agudas independentes.", keywords: ["corner", "cusp", "k"] },
            { id: "p09-n-y", name: "Nó Simétrico (Symmetric)", unit: "Y", desc: "Alinha ambas as alças opostas com exatamente o mesmo comprimento.", keywords: ["symmetric", "y"] },
            { id: "p09-n-l", name: "Converter Trecho em Linha", unit: "L", desc: "Transforma o segmento curvo sob o cursor em reta simples.", keywords: ["line", "l"] },
            { id: "p09-n-a", name: "Converter Trecho em Arco", unit: "A", desc: "Converte o segmento em arco circular com alça interativa de curvatura.", keywords: ["arc", "a"] },
            { id: "p09-n-b", name: "Converter Trecho em Bézier", unit: "B", desc: "Converte reta ou arco em curva Bézier cúbica com duas alças de controle.", keywords: ["bezier", "b"] },
            { id: "p09-n-i", name: "Inserir Nó / Ponte", unit: "I", desc: "Divide o segmento inserindo novo nó no cursor sem alterar a forma.", keywords: ["insert node", "i"] },
            { id: "p09-n-p", name: "Definir Ponto Inicial (Start Point)", unit: "P", desc: "Marca o nó clicado com quadrado verde definindo onde os percursos CAM mergulham.", keywords: ["start point", "p"] },
            { id: "p09-n-c", name: "Cortar Vetor", unit: "C", desc: "Abre ou separa o contorno no nó ou ponto apontado.", keywords: ["cut vector", "c"] },
            { id: "p09-n-r", name: "Remover Trecho", unit: "R", desc: "Exclui apenas o segmento entre dois nós abrindo o vetor.", keywords: ["remove span", "r"] },
            { id: "p09-n-d", name: "Excluir Nó / Ponte", unit: "D", desc: "Apaga o nó selecionado unindo os nós vizinhos.", keywords: ["delete node", "d"] },
            { id: "p09-n-arrows", name: "Mostrar Setas de Direção do Vetor", unit: "Checkbox", desc: "Exibe setas indicativas exclusivamente no modo Edição de Nós.", keywords: ["direction arrows"] }
          ]
        },
        {
          id: "p09-bridges",
          title: "Parâmetros Individuais de Pontes de Fixação (Tabs)",
          keywords: ["pontes", "tabs", "bridges", "numero constante", "adaptativo", "comprimento", "espessura", "3d ramp", "2d flat", "ponto inicial"],
          params: [
            { id: "p09-br-method", name: "Método", unit: "Número constante / Espaçamento adaptativo / Espaçamento constante", desc: "Distribui pontes por contagem fixa, distância adaptativa a curvas ou passo uniforme.", keywords: ["method", "adaptive spacing"] },
            { id: "p09-br-num", name: "Quantidade / Distância", unit: "Contagem / mm", desc: "Número total de pontes ou distância entre elas ao longo do perímetro.", keywords: ["number", "distance"] },
            { id: "p09-br-start", name: "Adicionar ponte nos pontos iniciais", unit: "Checkbox", desc: "Insere obrigatoriamente uma ponte no vértice inicial verde do vetor.", keywords: ["bridge on start points"] },
            { id: "p09-br-len", name: "Comprimento (Length)", unit: "mm / in", desc: "Largura horizontal da ponte deixada sem corte.", keywords: ["bridge length"] },
            { id: "p09-br-thick", name: "Espessura (Thickness)", unit: "mm / in", desc: "Altura de material deixada no fundo segurando a peça recortada.", keywords: ["bridge thickness"] },
            { id: "p09-br-type", name: "Tipo: 3D (Rampa) vs. 2D (Plano)", unit: "Radio Buttons", desc: "3D em Rampa sobe e desce em triângulo evitando marcas verticais na borda; 2D Plano faz degrau reto.", keywords: ["3d ramp", "2d flat"] },
            { id: "p09-br-canvas", name: "Controles Manuais no Canvas", unit: "I / Arrastar / D", desc: "Tecla I insere manualmente, arraste círculo turquesa para mover, arraste alças brancas para redimensionar e D ou clique direito apaga.", keywords: ["turquoise", "drag"] }
          ]
        }
      ]
    },
    {
      id: "p10-offset-fillet",
      title: "Offset, Filete, Suavizar (Spline) e Ajustar Arcos",
      lead: "Cada direção, estilo de quina, modo de filete Dog-Bone/T-Bone e tolerância explicados separadamente.",
      meta: { menu: "Vetores → Offset / Filete / Suavizar / Ajustar Arcos", shortcut: "Shift+O (Offset)", dock: "Configurações da Ferramenta" },
      sections: [
        {
          id: "p10-offset",
          title: "Controles Individuais de Offset (Shift+O)",
          keywords: ["offset", "para fora", "para dentro", "ambos os lados", "arredondado", "vivo", "miter", "chanfrado", "tolerancia", "excluir originais"],
          params: [
            { id: "p10-off-dir-out", name: "Para Fora / Direita (Outwards)", unit: "Radio Button", desc: "Expande contornos fechados para fora (ou desloca abertos para a direita do vetor).", keywords: ["outwards"] },
            { id: "p10-off-dir-in", name: "Para Dentro / Esquerda (Inwards)", unit: "Radio Button", desc: "Encolhe contornos fechados para dentro (ou desloca abertos para a esquerda).", keywords: ["inwards"] },
            { id: "p10-off-dir-both", name: "Ambos os Lados (Both Sides)", unit: "Radio Button", desc: "Gera paralelas simétricas externas e internas ao mesmo tempo.", keywords: ["both sides"] },
            { id: "p10-off-round", name: "Canto: Arredondado (Radiused)", unit: "Radio Button", desc: "Contorna vértices convexos com arco exato do raio de offset.", keywords: ["radiused"] },
            { id: "p10-off-sharp", name: "Canto: Vivo (Miter) + Distância Máxima Viva", unit: "Radio + mm", desc: "Prolonga quinas pontiagudas até a distância limite antes de chanfrar.", keywords: ["miter", "sharp"] },
            { id: "p10-off-bevel", name: "Canto: Chanfrado (Bevelled)", unit: "Radio Button", desc: "Substitui cantos externos por chanfro reto.", keywords: ["bevelled", "chamfer"] },
            { id: "p10-off-tol", name: "Tolerância da Curva", unit: "mm", desc: "Precisão de discretização em curvas Bézier e arcos durante o offset.", keywords: ["curve tolerance"] },
            { id: "p10-off-del", name: "Excluir vetores originais", unit: "Checkbox", desc: "Remove os vetores originais após criar o offset.", keywords: ["delete original"] },
            { id: "p10-off-sel", name: "Selecionar novos vetores", unit: "Checkbox", desc: "Transfere a seleção automaticamente para as curvas geradas.", keywords: ["select new vectors"] }
          ]
        },
        {
          id: "p10-fillet",
          title: "Filete de Cantos (Todos os 5 Modos Interativos)",
          keywords: ["raio do filete", "filete normal", "dog bone", "t-bone", "arco externo", "estender canto vivo"],
          params: [
            { id: "p10-fil-rad", name: "Raio do Filete (Fillet Radius)", unit: "mm / in", desc: "Raio alvo de alívio ou arredondamento (use Diâmetro da Fresa ÷ 2 em encaixes CNC).", keywords: ["fillet radius"] },
            { id: "p10-fil-norm", name: "Arco Filete (Normal)", unit: "Modo Rádio", desc: "Substitui quinas internas ou externas por arco circular tangente.", keywords: ["fillet arc"] },
            { id: "p10-fil-dog", name: "Dog Bone (Alívio CNC)", unit: "Modo Rádio", desc: "Abre alívio circular diagonal a 45° nos cantos internos permitindo encaixe perfeito de espigas retangulares.", keywords: ["dog bone"] },
            { id: "p10-fil-tbone", name: "T-Bone (Alívio Lateral)", unit: "Modo Rádio", desc: "Desloca o semicírculo de alívio alinhado a apenas uma parede ocultando a folga na outra face.", keywords: ["t-bone"] },
            { id: "p10-fil-ext", name: "Arco Externo", unit: "Modo Rádio", desc: "Arredonda interseções convexas externas.", keywords: ["external arc"] },
            { id: "p10-fil-sharp", name: "Estender até Canto Vivo", unit: "Modo Rádio", desc: "Apara ou estende segmentos adjacentes até encontrarem um vértice vivo sem raio.", keywords: ["extend to sharp corner"] }
          ]
        },
        {
          id: "p10-spline-arcs",
          title: "Suavizar Vetores (Spline) e Ajustar Arcos",
          keywords: ["spline", "manter linhas maiores", "preservar trechos retos", "ajustar arcos", "preservar cantos vivos", "angulo limiar"],
          params: [
            { id: "p10-sp-tol", name: "Tolerância Spline", unit: "mm", desc: "Desvio máximo permitido ao converter polilinhas densas em curvas Bézier cúbicas suaves.", keywords: ["spline tolerance"] },
            { id: "p10-sp-straight", name: "Preservar/Ignorar Trechos Retos + Manter Linhas Maiores Que", unit: "Rádio + mm", desc: "Protege paredes retas intencionais acima do comprimento mínimo evitando arqueamento.", keywords: ["keep lines longer than"] },
            { id: "p10-fa-tol", name: "Tolerância Ajustar Arcos", unit: "mm", desc: "Aproxima segmentos lineares sequenciais em arcos circulares reais (G2/G3).", keywords: ["fit arcs tolerance"] },
            { id: "p10-fa-corner", name: "Preservar Cantos Vivos + Limiar Angular de Canto", unit: "Checkbox + °", desc: "Interrompe o ajuste de arco em vértices mais agudos que o ângulo limiar.", keywords: ["corner angle threshold"] }
          ]
        }
      ]
    },
    {
      id: "p11-booleans-trim",
      title: "Unir, Fechar, Booleanas, Aparar, Fatiar e Recortar",
      lead: "Cada modo individual de união, fechamento, booleana Clipper2, tesoura, fatiamento e recorte por fronteira.",
      meta: { menu: "Vetores → Unir / Fechar / Booleanas / Aparar / Fatiar / Recortar", shortcut: "Shift+X / Shift+S", dock: "Menu e Ferramenta" },
      sections: [
        {
          id: "p11-join-close",
          title: "Unir e Fechar Vetores (7 Modos)",
          keywords: ["unir", "fechar", "curva suave", "linha reta", "mover pontas", "coincidente"],
          params: [
            { id: "p11-jn-smooth", name: "Unir com Curva Suave", unit: "Vetores → Unir", desc: "Conecta vetores abertos usando trechos Bézier tangentes.", keywords: ["join smooth"] },
            { id: "p11-jn-line", name: "Unir com Linha Reta", unit: "Vetores → Unir", desc: "Conecta extremidades próximas com segmento reto.", keywords: ["join line"] },
            { id: "p11-jn-move", name: "Unir Movendo Pontas", unit: "Vetores → Unir", desc: "Puxa as extremidades até o ponto médio conectando sem criar trecho extra.", keywords: ["move ends"] },
            { id: "p11-jn-coinc", name: "Unir Nós Coincidentes", unit: "Vetores → Unir", desc: "Funde pontas sobrepostas dentro da tolerância espacial.", keywords: ["coincident"] },
            { id: "p11-cl-modes", name: "Fechar Vetores (Suave / Linha / Mover Ponta)", unit: "Vetores → Fechar", desc: "Fecha um contorno aberto sobre si mesmo por curva Bézier, reta ou ajuste de ponta.", keywords: ["close vectors"] }
          ]
        },
        {
          id: "p11-bool-cut",
          title: "Booleanas, Aparar (Tesoura), Fatiar e Recortar por Contorno",
          keywords: ["soldar", "uniao", "subtrair", "intersecao", "explodir", "aparar", "tesoura", "fatiar", "recortar contorno"],
          params: [
            { id: "p11-bo-weld", name: "Soldar (União / Weld)", unit: "Booleanas", desc: "Funde todos os contornos fechados sobrepostos em um contorno único externo.", keywords: ["weld", "union"] },
            { id: "p11-bo-sub", name: "Subtrair (Subtract)", unit: "Booleanas", desc: "Remove os contornos sobrepostos da forma base inicial.", keywords: ["subtract"] },
            { id: "p11-bo-int", name: "Interseção (Intersect)", unit: "Booleanas", desc: "Preserva somente a área comum compartilhada entre as formas.", keywords: ["intersect"] },
            { id: "p11-bo-exp", name: "Explodir (Explode)", unit: "Booleanas", desc: "Separa grupos ou contornos compostos com ilhas em objetos independentes.", keywords: ["explode"] },
            { id: "p11-trim", name: "Aparar Vetores (Tesoura)", unit: "Shift+X", desc: "Clique em qualquer trecho para apará-lo exatamente até as interseções vizinhas.", keywords: ["trim", "scissors", "shift+x"] },
            { id: "p11-slice", name: "Fatiar Vetores (Linha de Corte)", unit: "Shift+S", desc: "Corta todos os vetores cruzados ao longo de uma linha reta desenhada.", keywords: ["slice", "shift+s"] },
            { id: "p11-clip-in", name: "Recortar: Manter Interior (Crop)", unit: "Radio Mode", desc: "Descarta tudo o que estiver fora do último contorno fechado selecionado.", keywords: ["keep inside boundary", "crop"] },
            { id: "p11-clip-out", name: "Recortar: Manter Exterior (Punch)", unit: "Radio Mode", desc: "Perfura vazado interno removendo geometria dentro da moldura.", keywords: ["keep outside boundary", "punch"] },
            { id: "p11-clip-del", name: "Excluir vetor delimitador", unit: "Checkbox", desc: "Apaga o contorno usado como tesoura após aplicar o recorte.", keywords: ["delete clipping boundary"] }
          ]
        }
      ]
    },
    {
      id: "p12-arrays-envelope",
      title: "Matrizes, Colar na Curva e Distorção por Envelope",
      lead: "Cada campo de espaçamento, cópia circular, distribuição em curva e predefinição de envelope.",
      meta: { menu: "Vetores → Cópia Bloco/Rotativa / Curva / Envelope", shortcut: "—", dock: "Configurações da Ferramenta" },
      sections: [
        {
          id: "p12-arrays",
          title: "Controles de Matriz, Cópia Rotativa e Colar na Curva",
          keywords: ["linhas", "colunas", "folga", "passo", "deslocamento", "centro x", "angulo total", "girar objetos", "tangencial"],
          params: [
            { id: "p12-rows-cols", name: "Linhas (Y) e Colunas (X)", unit: "Contagens Inteiras", desc: "Quantidade de fileiras verticais Y e colunas horizontais X na matriz retangular.", keywords: ["rows", "columns"] },
            { id: "p12-gap-off", name: "Espaçamento por Folga (Gap) vs. Passo (Offset Pitch)", unit: "Radio Buttons", desc: "Gap mede espaço livre entre peças; Offset mede distância de centro a centro.", keywords: ["gap spacing", "offset spacing"] },
            { id: "p12-sp-xy", name: "Espaçamento X e Espaçamento Y", unit: "mm / in", desc: "Valores de folga ou passo em X e Y.", keywords: ["spacing x", "spacing y"] },
            { id: "p12-shifts", name: "Deslocamento Linha (X) e Coluna (Y)", unit: "mm / in", desc: "Cria arranjo escalonado estilo tijolo ou favo.", keywords: ["row shift", "column shift"] },
            { id: "p12-rot-cen", name: "Cópia Rotativa: Centro X / Centro Y", unit: "mm / in", desc: "Pivô central ao redor do qual as cópias circulares são posicionadas.", keywords: ["rotate center x"] },
            { id: "p12-rot-cnt", name: "Cópia Rotativa: Nº de Cópias e Ângulo Total", unit: "Contagem + °", desc: "Quantidade distribuída em 360° completos ou setor angular parcial.", keywords: ["number of copies", "total angle"] },
            { id: "p12-rot-obj", name: "Girar objetos com a curva", unit: "Checkbox", desc: "Rotaciona cada cópia radialmente acompanhando o ângulo em volta do centro.", keywords: ["rotate objects with curve"] },
            { id: "p12-pac-mode", name: "Colar na Curva: Nº de Itens vs. Distância", unit: "Rádio + Valor", desc: "Selecione objetos primeiro e curva guia por último para espaçar por quantidade ou distância fixa.", keywords: ["paste along curve", "item count"] },
            { id: "p12-pac-align", name: "Alinhar objetos tangencialmente à curva", unit: "Checkbox", desc: "Orienta cada cópia segundo a tangente local do caminho guia.", keywords: ["tangentially"] }
          ]
        },
        {
          id: "p12-env",
          title: "Controles de Distorção por Envelope",
          keywords: ["envelope", "arco superior", "trapezio", "ampulheta", "intensidade"],
          params: [
            { id: "p12-env-preset", name: "Predefinição (Preset)", unit: "Arco Sup/Inf | Trapézio | Ampulheta", desc: "Seleciona curva de deformação paramétrica para letreiros e brasões.", keywords: ["arc top", "trapezoid", "hourglass"] },
            { id: "p12-env-int", name: "Intensidade", unit: "Slider / Spin", desc: "Define força e direção (côncava/convexa) da distorção.", keywords: ["intensity"] }
          ]
        }
      ]
    },
    {
      id: "p13-nesting-doctor",
      title: "Aproveitamento (Nesting), Doutor de Vetores e Medir",
      lead: "Cada controle de algoritmo Nesting, diagnósticos e reparos do Doutor de Vetores e leitura do Medidor.",
      meta: { menu: "Vetores → Aproveitamento (Nesting) / Doutor de Vetores / Medir", shortcut: "—", dock: "Configurações da Ferramenta" },
      sections: [
        {
          id: "p13-nest",
          title: "Controles Individuais de Aproveitamento (Nesting)",
          keywords: ["nesting", "largura chapa", "altura chapa", "vetor recipiente", "folga pecas", "margem borda", "rotacao", "passo rotacao", "espelhamento", "furos", "guilhotina"],
          params: [
            { id: "p13-ns-mode", name: "Modo de Chapa: Modelo/Customizada vs. Vetor Recipiente", unit: "Radio Buttons", desc: "Distribui peças em chapas retangulares (criando novas chapas se preciso) ou dentro de contorno fechado irregular.", keywords: ["container vector", "custom sheet"] },
            { id: "p13-ns-dims", name: "Largura da Chapa (X) e Altura da Chapa (Y)", unit: "mm / in", desc: "Dimensões físicas da chapa de corte.", keywords: ["sheet width", "sheet height"] },
            { id: "p13-ns-clear", name: "Folga entre Peças (Part Clearance)", unit: "mm / in", desc: "Distância mínima de segurança entre peças (≥ diâmetro da fresa).", keywords: ["part clearance"] },
            { id: "p13-ns-margin", name: "Margem de Borda (Border Margin)", unit: "mm / in", desc: "Recuo perimetral em volta da chapa evitando grampos de fixação.", keywords: ["border margin"] },
            { id: "p13-ns-rot", name: "Permitir Rotação e Passo de Rotação (°)", unit: "Checkbox + °", desc: "Testa rotações pelo passo escolhido para maximizar encaixe (alerta quando <10° testa 36+ ângulos).", keywords: ["allow part rotation", "rotation step"] },
            { id: "p13-ns-mir", name: "Permitir Espelhamento (Flip)", unit: "Checkbox", desc: "Autoriza espelhar horizontalmente peças simétricas/reversíveis.", keywords: ["allow part mirroring"] },
            { id: "p13-ns-holes", name: "Encaixar em furos (Part-in-Part)", unit: "Checkbox", desc: "Aproveita aberturas internas grandes de outras peças para posicionar peças menores.", keywords: ["nest in holes", "part-in-part"] },
            { id: "p13-ns-guil", name: "Cortes Guilhotina + Direção (Ao longo X / Y)", unit: "Checkbox + Combo", desc: "Alinha peças em tiras retas de ponta a ponta para serra seccionadora; informa Chapas Usadas, Peças e Aproveitamento %.", keywords: ["guillotine cuts", "utilization"] }
          ]
        },
        {
          id: "p13-doc-meas",
          title: "Doutor de Vetores e Ferramenta Medir",
          keywords: ["doutor de vetores", "todas camadas visiveis", "camada ativa", "vetores selecionados", "tolerancia", "aberto", "coincidente", "autointersecao", "duplicado", "medir", "dx", "dy"],
          params: [
            { id: "p13-vd-scope", name: "Escopo: Todas Visíveis / Camada Ativa / Selecionados", unit: "Radio Buttons", desc: "Define quais vetores serão auditados.", keywords: ["active layer only"] },
            { id: "p13-vd-tol", name: "Tolerância (mm)", unit: "mm", desc: "Limiar de abertura e distância para detectar nós coincidentes e microfalhas.", keywords: ["doctor tolerance"] },
            { id: "p13-vd-repairs", name: "Diagnósticos e Reparos Automáticos", unit: "Botões de Correção", desc: "Destaca e corrige contornos abertos, nós duplicados, autointerseções e vetores duplicados.", keywords: ["self-intersections", "duplicate vectors"] },
            { id: "p13-ms-read", name: "Medir: Distância, Ângulo, dX, dY", unit: "Leitura ao Vivo", desc: "Mede exatamente comprimento euclidiano, ângulo e deslocamentos dX/dY entre pontos com Object Snap.", keywords: ["measure", "dx", "dy"] }
          ]
        }
      ]
    }
  ]
});
