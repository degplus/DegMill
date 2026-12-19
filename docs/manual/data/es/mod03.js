registerDegMillManualModule("es", {
  id: "mod-3-vectors",
  num: "03",
  title: "CAD Vectorial 2D y Edición",
  pages: [
    {
      id: "p07-primitives-text",
      title: "Primitivas Geométricas y Vector de Texto",
      lead: "Cada parámetro de creación para Líneas, Polilíneas, Bézier, Arcos, Rectángulos, Círculos, Elipses, Polígonos, Estrellas y Texto.",
      meta: { menu: "Vectores → Crear → ...", shortcut: "Shift+Q / Q / Shift+R / Shift+C...", dock: "Configuración de Herramienta" },
      sections: [
        {
          id: "p07-prim",
          title: "Parámetros Individuales de Primitivas 2D",
          keywords: ["linea", "polilinea", "bezier", "arco", "rectangulo", "circulo", "elipse", "poligono", "estrella"],
          params: [
            { id: "p07-line-xy", name: "Línea Única: Inicio/Fin X,Y, Longitud, Ángulo", unit: "Shift+Q", desc: "Crea segmento recto de 2 nodos por coordenadas o medida polar.", keywords: ["single line", "shift+q"] },
            { id: "p07-poly", name: "Polilínea: Siguiente Punto X / Y", unit: "Q", desc: "Añade vértices lineales sucesivos por clic o entrada numérica.", keywords: ["polyline", "q"] },
            { id: "p07-bez", name: "Curva Bézier", unit: "Shift+B", desc: "Traza splines cúbicas Bézier directamente en el lienzo.", keywords: ["bezier", "shift+b"] },
            { id: "p07-arc-3pt", name: "Arco: 3 Puntos (Inicio, Fin, Sobre Arco)", unit: "Shift+A", desc: "Construye arco pasando por tres puntos pulsados.", keywords: ["arc 3 points"] },
            { id: "p07-arc-cen", name: "Arco: Centro X/Y, Radio, Ángulo Inicio/Fin", unit: "Shift+A", desc: "Define arco circular exacto por centro, radio y barrido angular.", keywords: ["start angle", "end angle"] },
            { id: "p07-rect-wh", name: "Rectángulo: Ancho, Alto, Centro X/Y, Radio de Esquina", unit: "Shift+R", desc: "Crea rectángulos con esquinas redondeadas o invertidas.", keywords: ["rectangle", "corner radius", "shift+r"] },
            { id: "p07-circ", name: "Círculo: Radio, Diámetro, Centro X/Y", unit: "Shift+C", desc: "Dibuja círculos cerrados controlados por Radio o Diámetro.", keywords: ["circle", "diameter", "shift+c"] },
            { id: "p07-ellip", name: "Elipse: Radio X (Mayor), Radio Y (Menor), Centro X/Y, Ángulo", unit: "Shift+E", desc: "Dibuja elipses cerradas con inclinación.", keywords: ["ellipse", "radius x", "shift+e"] },
            { id: "p07-poly-sides", name: "Polígono: Lados, Radio, Centro X/Y, Ángulo", unit: "Menú Crear", desc: "Genera polígonos regulares cerrados de N lados.", keywords: ["polygon", "number of sides"] },
            { id: "p07-star-pts", name: "Estrella: Puntas, Radio Ext/Int, Centro X/Y, Ángulo", unit: "Menú Crear", desc: "Genera estrellas paramétricas.", keywords: ["star", "outer radius", "inner radius"] }
          ]
        },
        {
          id: "p07-text",
          title: "Parámetros Individuales de Vector de Texto",
          keywords: ["texto", "ttf", "truetype", "hershey", "negrita", "cursiva", "altura", "tracking", "origen"],
          params: [
            { id: "p07-txt-str", name: "Texto", unit: "Campo Texto", desc: "Cadena multilínea convertida en curvas vectoriales editables.", keywords: ["text input"] },
            { id: "p07-txt-ftype", name: "Tipo de Fuente", unit: "TrueType / Hershey Monotrazo", desc: "Elige fuentes rellenas TrueType (V-Bit/Cajera) o fuentes Hershey monotrazo.", keywords: ["hershey", "truetype"] },
            { id: "p07-txt-fam", name: "Familia TTF / Negrita / Cursiva", unit: "Selector + Casillas", desc: "Selecciona fuente del sistema y estilos.", keywords: ["bold", "italic"] },
            { id: "p07-txt-height", name: "Altura", unit: "mm / in", desc: "Altura física de mayúsculas.", keywords: ["text height"] },
            { id: "p07-txt-track", name: "Espaciado (Tracking)", unit: "% / mm", desc: "Separación horizontal entre letras.", keywords: ["tracking"] },
            { id: "p07-txt-orig", name: "Origen X / Y", unit: "mm / in", desc: "Coordenada ancla del rótulo con vista previa discontinua.", keywords: ["origin x", "origin y"] }
          ]
        }
      ]
    },
    {
      id: "p08-transform-align",
      title: "Transformar, Alinear Vectores y Reflejar Vectores",
      lead: "Cada parámetro de Transformar (T), los 9 comandos individuales de Alinear Vectores y las 11 opciones de Reflejar Vectores.",
      meta: { menu: "Vectores → Transformar / Alinear / Reflejar", shortcut: "T / F9 / Shift+F9", dock: "Configuración de Herramienta" },
      sections: [
        {
          id: "p08-transform",
          title: "Transformar e Inspector de Selección (T)",
          keywords: ["transformar", "x", "y", "ancho", "alto", "proporcion", "angulo", "pivote"],
          params: [
            { id: "p08-tr-xy", name: "Posición X / Y", unit: "mm / in", desc: "Desplaza la selección colocando el centro de su Bounding Box combinada en X/Y.", keywords: ["position x", "bbox center"] },
            { id: "p08-tr-wh", name: "Ancho / Alto", unit: "mm / in", desc: "Escala dimensiones horizontales y verticales.", keywords: ["width", "height"] },
            { id: "p08-tr-aspect", name: "Mantener Proporción (Aspect Ratio)", unit: "Casilla", desc: "Bloquea escalado proporcional entre Ancho y Alto.", keywords: ["maintain aspect ratio"] },
            { id: "p08-tr-rot", name: "Ángulo / Pivote X / Pivote Y", unit: "° + mm", desc: "Gira alrededor del centro o de un pivote X/Y personalizado.", keywords: ["angle", "pivot x"] }
          ]
        },
        {
          id: "p08-align",
          title: "Alinear Vectores (Los 9 Comandos Individuales)",
          keywords: ["alinear a la izquierda", "centro horizontal", "alinear derecha", "alinear arriba", "centro vertical", "alinear abajo", "mutuo", "ancla", "centrar en modelo", "f9", "shift+f9"],
          params: [
            { id: "p08-al-left", name: "Alinear a la Izquierda (Align Left)", unit: "Vectores → Alinear", desc: "Alinea el borde izquierdo de la selección con el borde izquierdo del vector ancla (último elegido).", keywords: ["align left", "alinear a la izquierda"] },
            { id: "p08-al-hcen", name: "Alinear Centro Horizontal", unit: "Vectores → Alinear", desc: "Alinea los centros X al centro X del vector ancla.", keywords: ["align horizontal center"] },
            { id: "p08-al-right", name: "Alinear a la Derecha (Align Right)", unit: "Vectores → Alinear", desc: "Alinea el borde derecho al borde derecho del vector ancla.", keywords: ["align right"] },
            { id: "p08-al-top", name: "Alinear Arriba / Superior (Align Top)", unit: "Vectores → Alinear", desc: "Alinea el borde superior al borde superior del vector ancla.", keywords: ["align top"] },
            { id: "p08-al-vcen", name: "Alinear Centro Vertical", unit: "Vectores → Alinear", desc: "Alinea los centros Y al centro Y del vector ancla.", keywords: ["align vertical center"] },
            { id: "p08-al-bot", name: "Alinear Abajo / Inferior (Align Bottom)", unit: "Vectores → Alinear", desc: "Alinea el borde inferior al borde inferior del vector ancla.", keywords: ["align bottom"] },
            { id: "p08-al-mutual", name: "Alinear al Centro (Mutuo / Combinado)", unit: "Vectores → Alinear", desc: "Requiere ≥3 entidades: mantiene fija la última ancla y traslada el resto en bloque rígido hasta el centro del ancla.", keywords: ["mutual", "combined"] },
            { id: "p08-al-anchor", name: "Alinear al Centro del Último Seleccionado (Ancla)", unit: "Shift+F9", desc: "Centra cada vector individualmente sobre el centro del último vector ancla.", keywords: ["shift+f9", "align to anchor"] },
            { id: "p08-al-model", name: "Centrar en el Modelo (Center in Model)", unit: "F9", desc: "Coloca el centro de la Bounding Box combinada exactamente en el centro del modelo.", keywords: ["f9", "center in model"] }
          ]
        },
        {
          id: "p08-mirror",
          title: "Reflejar Vectores (Los 11 Comandos y Opciones)",
          keywords: ["reflejar arriba", "reflejar centro", "reflejar abajo", "reflejar izquierda", "reflejar derecha", "sobre modelo", "linea seleccionada", "copiar originales", "unir reflejados"],
          params: [
            { id: "p08-mir-top", name: "Reflejar por Borde Superior (Mirror Over Top)", unit: "Menú / Panel", desc: "Voltea verticalmente usando el borde superior como eje.", keywords: ["mirror top"] },
            { id: "p08-mir-cv", name: "Reflejar por Centro (V)", unit: "Menú / Panel", desc: "Voltea verticalmente en el sitio alrededor del centro horizontal.", keywords: ["mirror center v"] },
            { id: "p08-mir-bot", name: "Reflejar por Borde Inferior (Mirror Over Bottom)", unit: "Menú / Panel", desc: "Voltea verticalmente usando el borde inferior como eje.", keywords: ["mirror bottom"] },
            { id: "p08-mir-left", name: "Reflejar por Borde Izquierdo (Mirror Over Left)", unit: "Menú / Panel", desc: "Voltea horizontalmente usando el borde izquierdo como eje.", keywords: ["mirror left"] },
            { id: "p08-mir-ch", name: "Reflejar por Centro (H)", unit: "Menú / Panel", desc: "Voltea horizontalmente en el sitio alrededor del centro vertical.", keywords: ["mirror center h"] },
            { id: "p08-mir-right", name: "Reflejar por Borde Derecho (Mirror Over Right)", unit: "Menú / Panel", desc: "Voltea horizontalmente usando el borde derecho como eje.", keywords: ["mirror right"] },
            { id: "p08-mir-modh", name: "Reflejar en Modelo (H)", unit: "Menú / Panel", desc: "Refleja horizontalmente respecto al eje central X del tablero.", keywords: ["across model h"] },
            { id: "p08-mir-modv", name: "Reflejar en Modelo (V)", unit: "Menú / Panel", desc: "Refleja verticalmente respecto al eje central Y del tablero.", keywords: ["across model v"] },
            { id: "p08-mir-line", name: "A través de Línea Seleccionada (Across Selected Line)", unit: "Panel", desc: "Refleja los vectores sobre la última línea guía de 2 puntos seleccionada.", keywords: ["across selected line"] },
            { id: "p08-mir-copy", name: "Copiar vectores originales (Ctrl)", unit: "Casilla", desc: "Conserva los originales creando duplicados reflejados (también manteniendo Ctrl).", keywords: ["copy original vectors"] },
            { id: "p08-mir-join", name: "Unir vectores reflejados (Join mirrored vectors)", unit: "Casilla", desc: "Suelda automáticamente los nodos coincidentes entre original y copia reflejada.", keywords: ["join mirrored vectors"] }
          ]
        }
      ]
    },
    {
      id: "p09-node-bridges",
      title: "Edición de Nodos (N) y Puentes de Sujeción (Tabs)",
      lead: "Cada tecla de Edición de Nodos (S/K/Y/L/A/B/I/P/C/R/D), coordenada y control de Puentes.",
      meta: { menu: "Vectores → Edición de Nodos / Puentes", shortcut: "N", dock: "Configuración de Herramienta" },
      sections: [
        {
          id: "p09-nodes",
          title: "Controles Individuales de Edición de Nodos (N)",
          keywords: ["nodo", "suave", "esquina", "cuspide", "simetrico", "tramo", "punto inicial", "cortar vector", "insertar", "quitar tramo", "borrar nodo"],
          params: [
            { id: "p09-n-xy", name: "Nodo # / X / Y", unit: "Cajas (mm)", desc: "Inspecciona índice activo y posiciona el nodo exactamente en X/Y.", keywords: ["node x", "node y"] },
            { id: "p09-n-s", name: "Nodo Suave (Smooth Node)", unit: "S", desc: "Convierte el vértice a tangente continua suave C1.", keywords: ["smooth", "s"] },
            { id: "p09-n-k", name: "Nodo en Esquina / Cúspide (Corner)", unit: "K", desc: "Desvincula tiradores Bézier logrando vértices agudos.", keywords: ["corner", "cusp", "k"] },
            { id: "p09-n-y", name: "Nodo Simétrico (Symmetric)", unit: "Y", desc: "Iguala dirección y longitud de ambos tiradores opuestos.", keywords: ["symmetric", "y"] },
            { id: "p09-n-l", name: "Convertir Tramo a Línea", unit: "L", desc: "Transforma el tramo curvo en segmento recto.", keywords: ["line", "l"] },
            { id: "p09-n-a", name: "Convertir Tramo a Arco", unit: "A", desc: "Convierte el tramo en arco circular con tirador de curvatura.", keywords: ["arc", "a"] },
            { id: "p09-n-b", name: "Convertir Tramo a Bézier", unit: "B", desc: "Convierte recta o arco en curva Bézier cúbica.", keywords: ["bezier", "b"] },
            { id: "p09-n-i", name: "Insertar Nodo / Puente", unit: "I", desc: "Divide el tramo añadiendo un nodo sin deformar la geometría.", keywords: ["insert node", "i"] },
            { id: "p09-n-p", name: "Definir Punto Inicial (Start Point)", unit: "P", desc: "Marca el vértice verde donde entran primero las trayectorias CAM.", keywords: ["start point", "p"] },
            { id: "p09-n-c", name: "Cortar Vector", unit: "C", desc: "Abre o divide el contorno en el nodo o punto señalado.", keywords: ["cut vector", "c"] },
            { id: "p09-n-r", name: "Eliminar Tramo", unit: "R", desc: "Elimina el segmento entre dos nodos abriendo el contorno.", keywords: ["remove span", "r"] },
            { id: "p09-n-d", name: "Borrar Nodo / Puente", unit: "D", desc: "Suprime el nodo enlazando los nodos adyacentes.", keywords: ["delete node", "d"] },
            { id: "p09-n-arrows", name: "Mostrar Flechas de Dirección del Vector", unit: "Casilla", desc: "Muestra sentido horario/antihorario durante Edición de Nodos.", keywords: ["direction arrows"] }
          ]
        },
        {
          id: "p09-bridges",
          title: "Parámetros Individuales de Puentes (Bridges / Tabs)",
          keywords: ["puentes", "tabs", "bridges", "numero constante", "espaciado adaptativo", "longitud", "espesor", "3d ramp", "2d flat", "puntos iniciales"],
          params: [
            { id: "p09-br-method", name: "Método", unit: "Número constante / Adaptativo / Espaciado constante", desc: "Coloca puentes por cantidad fija, densidad adaptativa o paso uniforme.", keywords: ["method", "adaptive spacing"] },
            { id: "p09-br-num", name: "Número / Distancia", unit: "Cantidad / mm", desc: "Cantidad de puentes por contorno o distancia entre ellos.", keywords: ["number", "distance"] },
            { id: "p09-br-start", name: "Añadir puente en puntos iniciales", unit: "Casilla", desc: "Fuerza una pestaña directamente sobre el nodo verde de inicio.", keywords: ["bridge on start points"] },
            { id: "p09-br-len", name: "Longitud (Length)", unit: "mm / in", desc: "Anchura horizontal sin cortar del puente.", keywords: ["bridge length"] },
            { id: "p09-br-thick", name: "Espesor (Thickness)", unit: "mm / in", desc: "Altura remanente en el fondo sujetando la pieza al tablero.", keywords: ["bridge thickness"] },
            { id: "p09-br-type", name: "Tipo: 3D (Rampa) vs. 2D (Plano)", unit: "Botones Radio", desc: "3D en Rampa sube/baja en triángulo evitando marcas; 2D Plano salta verticalmente.", keywords: ["3d ramp", "2d flat"] },
            { id: "p09-br-canvas", name: "Controles Manuales en Lienzo", unit: "I / Arrastrar / D", desc: "I inserta manualmente, arrastre círculo turquesa para mover, arrastre asas blancas para longitud, D o clic derecho borra.", keywords: ["turquoise", "drag"] }
          ]
        }
      ]
    },
    {
      id: "p10-offset-fillet",
      title: "Desfase (Offset), Redondeo, Spline y Ajustar Arcos",
      lead: "Cada dirección, esquina, modo de alivio Dog-Bone/T-Bone y tolerancia explicados individualmente.",
      meta: { menu: "Vectores → Desfase / Redondeo / Spline / Ajustar Arcos", shortcut: "Shift+O (Desfase)", dock: "Configuración de Herramienta" },
      sections: [
        {
          id: "p10-offset",
          title: "Controles Individuales de Desfase / Offset (Shift+O)",
          keywords: ["desfase", "offset", "hacia fuera", "hacia dentro", "ambos lados", "redondeada", "aguda", "miter", "chaflan", "tolerancia", "borrar originales"],
          params: [
            { id: "p10-off-dir-out", name: "Hacia Fuera / Derecha (Outwards)", unit: "Botón Radio", desc: "Expande contornos cerrados hacia afuera (o desplaza abiertos a la derecha).", keywords: ["outwards"] },
            { id: "p10-off-dir-in", name: "Hacia Dentro / Izquierda (Inwards)", unit: "Botón Radio", desc: "Contrae contornos cerrados hacia adentro (o a la izquierda).", keywords: ["inwards"] },
            { id: "p10-off-dir-both", name: "Ambos Lados (Both Sides)", unit: "Botón Radio", desc: "Genera paralelas simultáneas por ambos lados.", keywords: ["both sides"] },
            { id: "p10-off-round", name: "Esquina: Redondeada (Radiused)", unit: "Botón Radio", desc: "Rodea vértices convexos con arco del radio exacto de desfase.", keywords: ["radiused"] },
            { id: "p10-off-sharp", name: "Esquina: Aguda (Miter) + Distancia Máxima Aguda", unit: "Radio + mm", desc: "Prolonga picos agudos hasta el límite antes de biselar.", keywords: ["miter", "sharp"] },
            { id: "p10-off-bevel", name: "Esquina: Chaflán (Bevelled)", unit: "Botón Radio", desc: "Recorta vértices convexos con bisel recto.", keywords: ["bevelled", "chamfer"] },
            { id: "p10-off-tol", name: "Tolerancia de Curva", unit: "mm", desc: "Precisión geométrica al desfasar Béziers y arcos.", keywords: ["curve tolerance"] },
            { id: "p10-off-del", name: "Borrar vectores originales", unit: "Casilla", desc: "Elimina los trazos originales tras crear el desfase.", keywords: ["delete original"] },
            { id: "p10-off-sel", name: "Seleccionar nuevos vectores", unit: "Casilla", desc: "Transfiere la selección hacia los nuevos contornos.", keywords: ["select new vectors"] }
          ]
        },
        {
          id: "p10-fillet",
          title: "Redondeo de Esquinas (Los 5 Modos Interactivos)",
          keywords: ["radio redondeo", "arco redondeo", "dog bone", "t-bone", "arco externo", "extender esquina"],
          params: [
            { id: "p10-fil-rad", name: "Radio de Redondeo (Fillet Radius)", unit: "mm / in", desc: "Radio objetivo (use Diámetro de Fresa ÷ 2 en ranuras CNC).", keywords: ["fillet radius"] },
            { id: "p10-fil-norm", name: "Arco Redondeado (Normal)", unit: "Modo Radio", desc: "Inserta arco circular tangente en intersecciones.", keywords: ["fillet arc"] },
            { id: "p10-fil-dog", name: "Dog Bone (Alivio CNC)", unit: "Modo Radio", desc: "Mecaniza un alivio circular diagonal a 45° en esquinas interiores para encajar espigas cuadradas.", keywords: ["dog bone"] },
            { id: "p10-fil-tbone", name: "T-Bone (Alivio en Borde)", unit: "Modo Radio", desc: "Desplaza el alivio semicircular a lo largo de una pared ocultándolo en la cara contigua.", keywords: ["t-bone"] },
            { id: "p10-fil-ext", name: "Arco Externo", unit: "Modo Radio", desc: "Suaviza vértices externos convexos.", keywords: ["external arc"] },
            { id: "p10-fil-sharp", name: "Extender a Esquina Aguda", unit: "Modo Radio", desc: "Extiende tramos vecinos hasta encontrarse en punta viva sin radio.", keywords: ["extend to sharp corner"] }
          ]
        },
        {
          id: "p10-spline-arcs",
          title: "Suavizar Vectores (Spline) y Ajustar Arcos",
          keywords: ["spline", "mantener lineas mayores", "ajustar arcos", "preservar esquinas agudas", "umbral angular"],
          params: [
            { id: "p10-sp-tol", name: "Tolerancia Spline", unit: "mm", desc: "Desviación máxima al suavizar polilíneas densas con Béziers cúbicas.", keywords: ["spline tolerance"] },
            { id: "p10-sp-straight", name: "Preservar/Ignorar Tramos Rectos + Mantener Líneas Mayores Que", unit: "Radio + mm", desc: "Protege líneas rectas largas para que no se arqueen.", keywords: ["keep lines longer than"] },
            { id: "p10-fa-tol", name: "Tolerancia Ajustar Arcos", unit: "mm", desc: "Reemplaza microsegmentos por arcos circulares G2/G3.", keywords: ["fit arcs tolerance"] },
            { id: "p10-fa-corner", name: "Preservar Esquinas Agudas + Umbral Angular de Esquina", unit: "Casilla + °", desc: "Mantiene intactas esquinas más cerradas que el ángulo umbral.", keywords: ["corner angle threshold"] }
          ]
        }
      ]
    },
    {
      id: "p11-booleans-trim",
      title: "Unir, Cerrar, Booleanas, Recortar y Dividir",
      lead: "Cada modo individual de unión, cierre, booleana Clipper2, tijeras, división por línea y recorte por contorno.",
      meta: { menu: "Vectores → Unir / Cerrar / Booleanas / Recortar / Dividir", shortcut: "Shift+X / Shift+S", dock: "Menú y Herramienta" },
      sections: [
        {
          id: "p11-join-close",
          title: "Unir y Cerrar Vectores (7 Modos)",
          keywords: ["unir", "cerrar", "curva suave", "linea recta", "mover extremos", "coincidente"],
          params: [
            { id: "p11-jn-smooth", name: "Unir con Curva Suave", unit: "Vectores → Unir", desc: "Conecta extremos abiertos mediante Bézier tangente.", keywords: ["join smooth"] },
            { id: "p11-jn-line", name: "Unir con Línea Recta", unit: "Vectores → Unir", desc: "Conecta extremos cercanos mediante línea recta.", keywords: ["join line"] },
            { id: "p11-jn-move", name: "Unir Moviendo Extremos", unit: "Vectores → Unir", desc: "Une extremos directamente en su punto medio sin añadir tramos.", keywords: ["move ends"] },
            { id: "p11-jn-coinc", name: "Unir Nodos Coincidentes", unit: "Vectores → Unir", desc: "Funde extremos superpuestos dentro de la tolerancia.", keywords: ["coincident"] },
            { id: "p11-cl-modes", name: "Cerrar Vectores (Suave / Línea / Mover Extremo)", unit: "Vectores → Cerrar", desc: "Cierra un trazo abierto sobre sí mismo por curva, recta o ajuste de punta.", keywords: ["close vectors"] }
          ]
        },
        {
          id: "p11-bool-cut",
          title: "Booleanas, Recortar (Tijeras), Dividir y Recortar Contorno",
          keywords: ["soldar", "union", "restar", "interseccion", "explotar", "recortar", "tijeras", "dividir", "clip contorno"],
          params: [
            { id: "p11-bo-weld", name: "Soldar (Unión / Weld)", unit: "Booleanas", desc: "Fusiona formas cerradas superpuestas en un contorno exterior único.", keywords: ["weld", "union"] },
            { id: "p11-bo-sub", name: "Restar (Subtract)", unit: "Booleanas", desc: "Sustrae las formas solapadas respecto a la primera forma base.", keywords: ["subtract"] },
            { id: "p11-bo-int", name: "Intersección (Intersect)", unit: "Booleanas", desc: "Conserva únicamente la región común superpuesta.", keywords: ["intersect"] },
            { id: "p11-bo-exp", name: "Explotar (Explode)", unit: "Booleanas", desc: "Separa grupos o contornos compuestos en entidades individuales.", keywords: ["explode"] },
            { id: "p11-trim", name: "Recortar Vectores (Tijeras)", unit: "Shift+X", desc: "Pulse un segmento para recortarlo exactamente hasta los cruces cercanos.", keywords: ["trim", "scissors", "shift+x"] },
            { id: "p11-slice", name: "Dividir Vectores (Corte por Línea)", unit: "Shift+S", desc: "Corta todos los vectores cruzados a lo largo de una recta trazada.", keywords: ["slice", "shift+s"] },
            { id: "p11-clip-in", name: "Recortar Contorno: Mantener Interior (Crop)", unit: "Modo Radio", desc: "Descarta geometría fuera del último contorno cerrado elegido.", keywords: ["keep inside boundary", "crop"] },
            { id: "p11-clip-out", name: "Recortar Contorno: Mantener Exterior (Punch)", unit: "Modo Radio", desc: "Perfora un hueco interior usando el contorno marco.", keywords: ["keep outside boundary", "punch"] },
            { id: "p11-clip-del", name: "Borrar vector delimitador", unit: "Casilla", desc: "Elimina la forma usada como límite al finalizar el recorte.", keywords: ["delete clipping boundary"] }
          ]
        }
      ]
    },
    {
      id: "p12-arrays-envelope",
      title: "Matrices, Copiar en Curva y Distorsión Envolvente",
      lead: "Cada campo de separación, copia rotativa, distribución por curva y ajuste envolvente.",
      meta: { menu: "Vectores → Copia Bloque/Rotativa / Curva / Envolvente", shortcut: "—", dock: "Configuración de Herramienta" },
      sections: [
        {
          id: "p12-arrays",
          title: "Controles de Matriz, Copia Rotativa y Pegar en Curva",
          keywords: ["filas", "columnas", "holgura", "paso", "desplazamiento", "centro x", "angulo total", "rotar objetos", "tangencial"],
          params: [
            { id: "p12-rows-cols", name: "Filas (Y) y Columnas (X)", unit: "Enteros", desc: "Cantidad de filas verticales Y y columnas horizontales X en la matriz bloque.", keywords: ["rows", "columns"] },
            { id: "p12-gap-off", name: "Separación por Holgura (Gap) vs. Paso (Offset Pitch)", unit: "Botones Radio", desc: "Gap mide espacio libre entre piezas; Offset mide distancia centro a centro.", keywords: ["gap spacing", "offset spacing"] },
            { id: "p12-sp-xy", name: "Espaciado X y Espaciado Y", unit: "mm / in", desc: "Valores horizontales y verticales de separación.", keywords: ["spacing x", "spacing y"] },
            { id: "p12-shifts", name: "Desplazamiento Fila (X) y Columna (Y)", unit: "mm / in", desc: "Escalonamiento tipo ladrillo entre filas o columnas.", keywords: ["row shift", "column shift"] },
            { id: "p12-rot-cen", name: "Copia Rotativa: Centro X / Centro Y", unit: "mm / in", desc: "Centro de giro alrededor del cual se replican los objetos.", keywords: ["rotate center x"] },
            { id: "p12-rot-cnt", name: "Copia Rotativa: Copias y Ángulo Total", unit: "Conteo + °", desc: "Número de copias en 360° o sector parcial.", keywords: ["number of copies", "total angle"] },
            { id: "p12-rot-obj", name: "Rotar objetos con la curva", unit: "Casilla", desc: "Gira cada copia radialmente acompañando su ángulo.", keywords: ["rotate objects with curve"] },
            { id: "p12-pac-mode", name: "Copiar en Curva: Nº de Copias vs. Distancia", unit: "Radio + Valor", desc: "Seleccione objetos primero y curva guía al final para repartir por cantidad o paso fijo.", keywords: ["paste along curve", "item count"] },
            { id: "p12-pac-align", name: "Alinear objetos tangencialmente a la curva", unit: "Casilla", desc: "Gira cada copia siguiendo la tangente local de la guía.", keywords: ["tangentially"] }
          ]
        },
        {
          id: "p12-env",
          title: "Controles de Distorsión Envolvente",
          keywords: ["envolvente", "arco superior", "trapecio", "reloj arena", "intensidad"],
          params: [
            { id: "p12-env-preset", name: "Preajuste (Preset)", unit: "Arco Sup/Inf | Trapecio | Reloj Arena", desc: "Selecciona deformación paramétrica no lineal para rótulos y escudos.", keywords: ["arc top", "trapezoid", "hourglass"] },
            { id: "p12-env-int", name: "Intensidad", unit: "Deslizador / Caja", desc: "Controla amplitud y sentido de la curvatura.", keywords: ["intensity"] }
          ]
        }
      ]
    },
    {
      id: "p13-nesting-doctor",
      title: "Anidado (Nesting), Doctor de Vectores y Medir",
      lead: "Cada control del algoritmo Nesting, diagnósticos y reparaciones del Doctor de Vectores y medición.",
      meta: { menu: "Vectores → Anidado (Nesting) / Doctor / Medir", shortcut: "—", dock: "Configuración de Herramienta" },
      sections: [
        {
          id: "p13-nest",
          title: "Controles Individuales de Anidado (Nesting)",
          keywords: ["anidado", "nesting", "ancho tablero", "alto tablero", "vector contenedor", "holgura", "margen", "rotacion", "reflejo", "huecos", "guillotina"],
          params: [
            { id: "p13-ns-mode", name: "Modo Tablero: Modelo/Personalizado vs. Vector Contenedor", unit: "Botones Radio", desc: "Acomoda piezas en tableros rectangulares o dentro de un contorno irregular.", keywords: ["container vector", "custom sheet"] },
            { id: "p13-ns-dims", name: "Ancho Tablero (X) y Alto Tablero (Y)", unit: "mm / in", desc: "Medidas físicas de la plancha.", keywords: ["sheet width", "sheet height"] },
            { id: "p13-ns-clear", name: "Holgura entre Piezas (Part Clearance)", unit: "mm / in", desc: "Separación mínima garantizada entre contornos (≥ diámetro de fresa).", keywords: ["part clearance"] },
            { id: "p13-ns-margin", name: "Margen de Borde (Border Margin)", unit: "mm / in", desc: "Zona libre perimetral evitando pinzas y bridas.", keywords: ["border margin"] },
            { id: "p13-ns-rot", name: "Permitir Rotación y Paso de Rotación (°)", unit: "Casilla + °", desc: "Prueba ángulos según paso elegido (avisa cuando <10° prueba 36+ ángulos).", keywords: ["allow part rotation", "rotation step"] },
            { id: "p13-ns-mir", name: "Permitir Reflejo (Flip)", unit: "Casilla", desc: "Permite voltear horizontalmente piezas reversibles.", keywords: ["allow part mirroring"] },
            { id: "p13-ns-holes", name: "Anidar en huecos (Part-in-Part)", unit: "Casilla", desc: "Aprovecha recortes interiores grandes para alojar piezas menores.", keywords: ["nest in holes", "part-in-part"] },
            { id: "p13-ns-guil", name: "Cortes de Guillotina + Dirección (X / Y)", unit: "Casilla + Combo", desc: "Alinea piezas en tiras rectas para sierra escuadradora; informa tableros y Aprovechamiento %.", keywords: ["guillotine cuts", "utilization"] }
          ]
        },
        {
          id: "p13-doc-meas",
          title: "Doctor de Vectores y Herramienta Medir",
          keywords: ["doctor de vectores", "capas visibles", "capa activa", "vectores seleccionados", "tolerancia", "abierto", "coincidente", "autointerseccion", "duplicado", "medir", "dx", "dy"],
          params: [
            { id: "p13-vd-scope", name: "Ámbito: Todas Visibles / Capa Activa / Seleccionados", unit: "Botones Radio", desc: "Acota el análisis geométrico.", keywords: ["active layer only"] },
            { id: "p13-vd-tol", name: "Tolerancia (mm)", unit: "mm", desc: "Umbral para detectar huecos abiertos y nodos repetidos.", keywords: ["doctor tolerance"] },
            { id: "p13-vd-repairs", name: "Diagnósticos y Reparaciones Automáticas", unit: "Botones de Corrección", desc: "Resalta y repara contornos abiertos, nodos coincidentes, autointersecciones y duplicados.", keywords: ["self-intersections", "duplicate vectors"] },
            { id: "p13-ms-read", name: "Medir: Distancia, Ángulo, dX, dY", unit: "Lecturas", desc: "Mide longitud exacta, ángulo y deltas dX/dY entre dos puntos con ajuste snap.", keywords: ["measure", "dx", "dy"] }
          ]
        }
      ]
    }
  ]
});
