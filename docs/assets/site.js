// Voluntary support channels shown on docs/support.html.
const DEGMILL_SUPPORT_CONFIG = {
  previewMode: false,
  githubSponsorsUrl: "",
  kofiUrl: "https://ko-fi.com/degplus",
  pixUrl: "https://buy.stripe.com/7sY5kD3DR0XD2lH8gu0kE01",
  cryptoAddress: "0xAE42C87F0398ee75bec644909E9287f19C4FC16f",
  cryptoNetworks: "Ethereum • BNB Chain • Polygon • Base • Arbitrum • Optimism (ETH / USDC / USDT)"
};

const SITE_I18N = {
  en: {
    navCapabilities: "Capabilities",
    navWorkflow: "Workflow",
    navManual: "User Manual",
    navDownloads: "Downloads",
    navSupport: "Support",
    navCta: "Download",
    heroEyebrow: "v1.0.0 • GNU GPL v3+ Open Source",
    heroTitle: "Precision 2.5D & 3D CAD/CAM. Built Open.",
    heroLead: "2D vectors, 3D relief sculpting, CAM toolpaths, and real-time Dexel simulation in native C++20.",
    ctaPrimary: "Download v1.0.0",
    ctaDownloadLinux: "Download for Linux (.deb)",
    ctaDownloadWindows: "Download for Windows (x64)",
    ctaDownloadWindowsExe: "Download Installer (.exe)",
    ctaDownloadMac: "Download for macOS (.zip)",
    ctaManual: "User Manual",
    ctaSource: "Source Code",
    heroMeta: "Linux • Windows • macOS • English, Português (BR), Español",
    shotLabelDark: "Dark Studio Workspace",
    shotLabelLight: "Light Mode Workspace",
    shotLabelSim: "3D Dexel Machining Simulation",
    spec1Label: "Architecture",
    spec1Val: "Native C++20 & Qt 6",
    spec2Label: "Geometry & 3D",
    spec2Val: "Clipper2 & OpenCASCADE",
    spec3Label: "Simulation",
    spec3Val: "Real-Time 3D Dexel Stock",
    spec4Label: "Controllers",
    spec4Val: "12 .degpost Presets",
    spec5Label: "License",
    capKicker: "Core Engineering",
    capTitle: "Everything from vector drafting to verified G-code in one workspace",
    capSub: "Designed for CNC woodworkers, luthiers, signmakers, and makers who want full control over geometry, reliefs, and toolpaths.",
    p1Title: "2D Vector CAD & Node Precision",
    p1Body: "Draft lines, polylines, arcs, polygons, stars, cubic Béziers, and text with TrueType system fonts or embedded single-line Hershey fonts. Clean geometry with Node Editing (N), Vector Doctor, Clipper2 offsets and booleans, Dog-Bone/T-Bone fillets, Trim, Nesting, and Envelope Distortion.",
    p1Tag2: "Node Editing (N)",
    p1Tag4: "Shape Nesting",
    p1Tag5: "Vector Library",
    p2Title: "Heightfield Modeling & 3D Sculpting",
    p2Body: "Model double-sided Front and Back relief stacks from vectors or grayscale images. Use Shape Editor (F12), Extrude, Two-Rail Sweep, Spin/Turn, Weave, Texture Generator, and interactive 3D Sculpt brushes, or import STL, OBJ, IGES, STEP meshes and read-only legacy .art / .rlf archives.",
    p2Tag3: "5 Sculpt Brushes",
    p3Title: "2.5D & 3D CNC Toolpath Strategies",
    p3Body: "Program 2D Profile cuts with smooth/helical ramps, lead-in/out, and 2D/3D bridges; 2D Pockets with Offset, Adaptive, or Raster clearing and island protection; V-Carve with corner lifting; Peck Drilling; 3D Relief Finishing; Z-Level Roughing; Feature Machining; and 2D Roundover.",
    p3Tag5: "SQLite Tool Database",
    p4Title: "Dexel Simulation & Post-Processors",
    p4Body: "Inspect cuts before touching your machine with fast or animated 3D Dexel simulation, waste-material removal, Relief-from-Simulation, Toolpath Sanity Checker, arc fitting, and customizable .degpost post-processors for GRBL, Mach3, LinuxCNC, Syntec, and Generic G-Code.",
    p4Tag5: "1:1 Tiled PDF Print",
    interopKicker: "Interoperability & Migration",
    interopTitle: "Bring your existing .art & .rlf workshop library",
    interopSub: "Your designs belong to you. Open legacy .art projects and .rlf 3D reliefs in read-only mode, review components with the Import Assistant, and continue working natively in .deg.",
    interopItem1Title: "Selective .art Project Import (Read-Only)",
    interopItem1Body: "Recovers sheet dimensions, 2D vector layers, 3D relief matrices, and supported toolpaths via the guided Import Assistant.",
    interopItem2Title: "Standalone .rlf 3D Reliefs",
    interopItem2Body: "Loads .rlf heightfields straight into DegMill's Front/Back relief stack for sculpting, combining, and 3D CAM.",
    interopItem3Title: "Open Future in Native .deg",
    interopItem3Body: "Inspect geometry, relief Z heights, and stock zero, then save into a portable .deg project free from legacy lock-in.",
    interopBtn: "Read Migration Guide in Manual",
    interopNote: "Read-only interoperability — inspect imported data before saving to .deg.",
    interopCaption: "Legacy .art Import Assistant — selectively import Sheet Dimensions, 2D Vectors, 3D Reliefs, and CNC Toolpaths.",
    wfKicker: "Shop-Floor Workflow",
    wfTitle: "From raw stock setup to simulated G-code in four clear steps",
    wfSub: "Every project lives inside a single self-contained .deg container with full Undo/Redo across 2D, 3D, and CAM.",
    w1Title: "Setup Stock & Origin",
    w1Body: "Define stock dimensions, XY origin (Center or Bottom-Left), Z zero (Top or Machine Bed), units (mm/in), and grid resolution.",
    w2Title: "Draft Vectors or 3D Relief",
    w2Body: "Draw or import DXF/SVG vectors, trace bitmaps, build multi-layer 3D reliefs, import STL/STEP models, or migrate read-only legacy .art / .rlf workshop archives into native .deg.",
    w3Title: "Assign Toolpaths",
    w3Body: "Pick cutters from your persistent SQLite library and compute 2D, V-Carve, Drilling, or 3D roughing and finishing passes.",
    w4Title: "Simulate & Export G-Code",
    w4Body: "Verify Safe Z, bounds, and 3D stock removal in Dexel simulation, then export G-code for GRBL, Mach3, or LinuxCNC.",
    dlKicker: "Releases",
    dlTitle: "Download DegMill v1.0.0",
    dlSub: "Portable, self-contained builds for Linux, Windows, and macOS published on GitHub Releases with SHA-256 checksums.",
    dlLinuxTitle: "Linux (x86_64)",
    dlLinuxDesc: "Universal .AppImage, .deb package & APT repository (Ubuntu/Debian/LinuxCNC), and portable .tar.gz with Qt 6, OpenCASCADE, and .degpost presets.",
    dlWinTitle: "Windows (x64)",
    dlWinDesc: "Windows x64 installer (.exe) and portable .zip archive with MSVC & OpenMP runtimes, Qt 6, OpenCASCADE, and .degpost post-processors.",
    dlMacTitle: "macOS (Apple Silicon)",
    dlMacDesc: "Portable unsigned .app bundle (Experimental / Community-Tested — built & unit-tested in CI, awaiting physical Mac verification; feedback welcome on GitHub).",
    dlExperimental: "Experimental",
    dlRecommended: "Your OS",
    dlLinuxDebBtn: "Download .deb (Ubuntu/Debian)",
    dlLinuxAppImageBtn: "Download .AppImage (All Distros)",
    dlLinuxTarBtn: "Download Portable .tar.gz",
    dlWinBtn: "Download .zip (Windows x64)",
    dlWinExeBtn: "Download Installer (.exe)",
    dlWinZipBtn: "Download Portable .zip",
    dlMacBtn: "Download .zip (macOS arm64)",
    dlShaLink: "SHA256SUMS.txt (v1.0.0)",
    dlAllReleasesLink: "All Releases & Notes on GitHub",
    verifySummary: "Checksums (SHA256SUMS.txt) & First-Run Notes for Windows / macOS",
    verifySha: "Every release ships with a SHA256SUMS.txt file so you can verify archive integrity before running (for example on Windows PowerShell: Get-FileHash DegMill-1.0.0-windows-x64.zip -Algorithm SHA256, or sha256sum -c SHA256SUMS.txt on Linux/macOS).",
    verifyWin: "Windows SmartScreen: Because community GPL releases do not carry a paid commercial EV Code Signing certificate, Microsoft Defender SmartScreen may display an initial prompt. After checking the SHA-256 hash, choose More info → Run anyway.",
    verifyMac: "macOS Gatekeeper: On macOS, unsigned open-source .app bundles require opening via Right-Click → Open on first launch, or clearing the quarantine attribute in Terminal: xattr -dr com.apple.quarantine DegMill.app.",
    aptSummary: "Ubuntu / Debian / LinuxCNC APT Repository (Automatic Updates)",
    aptIntro: "Add the signed DegMill APT repository once to install and receive automatic updates via sudo apt update && sudo apt upgrade:",
    aptNote: "Standalone .deb and portable .tar.gz packages are also published on GitHub Releases.",
    comKicker: "Open Source & Safety",
    comTitle: "Documentation, Community & CNC Responsibility",
    comSub: "Free software under GNU GPL v3.0 or later — study the code, customize post-processors, or contribute upstream.",
    comCard1Title: "Manual, Source Code & Discussions",
    comCard1Body: "Explore the searchable parameter-by-parameter User Manual, inspect the C++20 source code, share custom .degpost presets, or report issues on GitHub.",
    comBtnManual: "Open User Manual",
    comBtnRepo: "GitHub Repository",
    comBtnDiscuss: "Discussions",
    comCard2Title: "CNC Safety & License Notice (AS IS)",
    comCard2Body: "Distributed under GNU GPL v3.0 or later without warranty (Sections 15 & 16). CNC machining involves high-speed cutters and moving axes — always verify toolpaths, feeds, RPM, Safe Z clearances, fixturing, and perform an air-cut dry run before cutting material.",
    supPageTitle: "Support DegMill — Voluntary Open-Source Support",
    supBackBtn: "← Back to DegMill",
    supKicker: "Voluntary Support",
    supTitle: "Support Ongoing Development",
    supSub: "DegMill is free forever with no paywalls. Buy the developer a coffee or sponsor ongoing cross-platform maintenance and testing.",
    supSponsorsTitle: "GitHub Sponsors",
    supSponsorsBody: "Monthly or one-time open-source sponsorship directly via GitHub.",
    supSponsorsBtn: "Sponsor on GitHub",
    supKofiTitle: "Ko-fi (Buy a Coffee)",
    supKofiBody: "Support DegMill internationally with quick one-time coffee contributions.",
    supKofiBtn: "Buy a Coffee on Ko-fi",
    supPixTitle: "Brazil (Pix)",
    supPixBody: "Quick Pix support in BRL via Stripe without international currency conversion fees.",
    supPixBtn: "Support via Pix",
    supCryptoTitle: "Crypto (MetaMask / EVM)",
    supCryptoBody: "Voluntary crypto contributions to the dedicated DegMill EVM wallet address.",
    supCryptoBtn: "Copy Wallet Address",
    supCryptoCopied: "Copied",
    supCryptoCopyFailed: "Copy failed",
    supPageNote: "DegMill has no subscriptions, no nagware, and no paid tiers. All contributions are 100% voluntary.",
    supPreviewNote: "Link coming soon",
    privPageTitle: "Privacy Policy — DegMill",
    privKicker: "Privacy & Zero Telemetry",
    privTitle: "Privacy Policy",
    privSub: "DegMill is built local-first and offline by design. Below is a clear summary of how data is handled across the desktop software, this website, and optional third-party payment platforms.",
    privS1Title: "1. DegMill Desktop Software (100% Offline)",
    privS1Body: "The DegMill desktop application operates completely offline and contains no background telemetry, crash reporting servers, license check-ins, or usage tracking. Your CAD/CAM projects, vectors, reliefs, tool libraries, and G-code files stay strictly on your own computer. External links (User Manual, Website, Support, or GitHub Issues) only open in your system browser when you explicitly click them.",
    privS2Title: "2. Website & Online User Manual (GitHub Pages)",
    privS2Body: "This static website and online manual are hosted on GitHub Pages. They do not use advertising trackers, third-party analytics scripts, or tracking cookies. Your browser may store only your selected UI language preference (degmill_lang) locally in localStorage so the site remembers your language across visits. GitHub Pages infrastructure may process standard HTTP server access logs (such as IP address and user-agent) in accordance with GitHub's Privacy Statement.",
    privS3Title: "3. Voluntary Support & Payment Processing (Stripe / Ko-fi)",
    privS3Body: "If you choose to send a voluntary one-time tip through third-party platforms linked on the Support page (such as Stripe Payment Links or Ko-fi), payment information (for example name, email for receipt delivery, billing method, or Pix details) is collected and processed directly by those payment processors under their own privacy and security policies. DegMill never sees or stores full credit card numbers or banking credentials. Minimal transaction metadata provided by the payment processor (such as payer display name, email, amount, and receipt ID) is used solely to issue receipts, prevent fraud, comply with tax/accounting obligations, or handle charge inquiries/refunds, and is never sold or shared for marketing.",
    privS4Title: "4. Security, Data Retention & Contact",
    privS4Body: "Payment processing relies on PCI-DSS compliant third-party infrastructure (Stripe / Ko-fi) with encrypted TLS transport. For questions about software privacy, transaction receipts, or refund/data requests, contact the project maintainer via the support email shown on your payment receipt or open an inquiry on the official GitHub repository.",
    privUpdated: "Last updated: December 2026 • DegPlus / DegMill Project",
    termsPageTitle: "Terms of Service — DegMill",
    termsKicker: "Licensing & Terms",
    termsTitle: "Terms of Service",
    termsSub: "Terms governing the use of the DegMill open-source software, online documentation, and optional voluntary tips.",
    termsS1Title: "1. Open-Source License (GNU GPL v3+)",
    termsS1Body: "DegMill source code and pre-built binaries are distributed free of charge under the GNU General Public License v3.0 or later (GPL-3.0-or-later). You are free to use, study, modify, and redistribute the software in accordance with the terms of the GPL v3 license. The online manual and website materials are provided for informational and educational use.",
    termsS2Title: "2. Disclaimer of Warranty & CNC Safety Responsibility",
    termsS2Body: "In accordance with Sections 15 and 16 of the GNU General Public License v3, DegMill is provided \"AS IS\" without warranty of any kind, express or implied, including merchantability or fitness for a particular purpose. CNC machining involves high-speed rotating cutters and moving axes. You are solely responsible for verifying every toolpath, feed rate, plunge rate, spindle RPM, Safe Z height, workholding fixture, and G-code program before running physical machinery, and for performing dry-run / air-cut checks.",
    termsS3Title: "3. Voluntary Tips & Refunds",
    termsS3Body: "Any payment made through the links on the Support page (such as Ko-fi, Stripe Payment Links, or EVM transfers) is a strictly voluntary one-time tip to appreciate and support ongoing maintenance of free software and public technical documentation. Tips are not software license purchases, subscriptions, commercial support contracts, or tax-deductible charitable donations, and grant no exclusive features or service-level guarantees. If an accidental or duplicate payment occurs via Stripe or Ko-fi, please contact the maintainer using the support email shown on your receipt within 7 days to request a review and refund.",
    termsS4Title: "4. Trademarks & Contact",
    termsS4Body: "Use of the DegMill name and branding is governed by TRADEMARKS.md. Support inquiries, bug reports, and technical questions may be submitted via GitHub Issues or the support contact listed on your payment receipt.",
    termsUpdated: "Last updated: December 2026 • DegPlus / DegMill Project",
    legalBtnIssues: "GitHub Issues (Support)",
    footerLeft: "Copyright (C) 2026 DegPlus • DegMill v1.0.0 • GNU GPL-3.0-or-later",
    footerPrivacy: "Privacy",
    footerTerms: "Terms",
    footerContrib: "Contributing",
    footerTrademarks: "Trademarks"
  },
  pt: {
    navCapabilities: "Recursos",
    navWorkflow: "Fluxo",
    navManual: "Manual Online",
    navDownloads: "Downloads",
    navSupport: "Apoiar",
    navCta: "Baixar",
    heroEyebrow: "v1.0.0 • Código Aberto GNU GPL v3+",
    heroTitle: "CAD/CAM 2.5D e 3D de Precisão. Aberto para Todos.",
    heroLead: "Vetores 2D, modelagem e escultura de relevo 3D, percursos CAM e simulação sólida Dexel em C++20 nativo.",
    ctaPrimary: "Baixar v1.0.0",
    ctaDownloadLinux: "Baixar para Linux (.deb)",
    ctaDownloadWindows: "Baixar para Windows (x64)",
    ctaDownloadWindowsExe: "Baixar Instalador (.exe)",
    ctaDownloadMac: "Baixar para macOS (.zip)",
    ctaManual: "Manual do Usuário",
    ctaSource: "Código-Fonte",
    heroMeta: "Linux • Windows • macOS • Inglês, Português (BR), Espanhol",
    shotLabelDark: "Workspace Dark Studio",
    shotLabelLight: "Workspace Tema Claro",
    shotLabelSim: "Simulação Sólida 3D Dexel",
    spec1Label: "Arquitetura",
    spec1Val: "C++20 & Qt 6 Nativos",
    spec2Label: "Geometria & 3D",
    spec2Val: "Clipper2 & OpenCASCADE",
    spec3Label: "Simulação",
    spec3Val: "Bloco Sólido Dexel 3D",
    spec4Label: "Controladoras",
    spec4Val: "12 Presets .degpost",
    spec5Label: "Licença",
    capKicker: "Engenharia Principal",
    capTitle: "Do desenho vetorial ao G-code verificado em um único ambiente",
    capSub: "Feito para marceneiros CNC, luthiers, fabricantes de placas e makers que exigem controle total sobre vetores, relevos e percursos.",
    p1Title: "CAD Vetorial 2D e Edição de Nós",
    p1Body: "Desenhe linhas, polilinhas, arcos, polígonos, estrelas, curvas Bézier cúbicas e texto com fontes TrueType ou fontes Hershey de traço único embutidas. Limpe e prepare contornos com Edição de Nós (N), Vector Doctor, Offsets/Booleanas Clipper2, Chanfros Dog-Bone/T-Bone, Trim, Nesting e Distorção por Envelope.",
    p1Tag2: "Edição de Nós (N)",
    p1Tag4: "Nesting Automático",
    p1Tag5: "Biblioteca Vetorial",
    p2Title: "Modelagem Heightfield e Escultura 3D",
    p2Body: "Modele relevos 3D Frente e Verso a partir de vetores ou imagens em tons de cinza. Use Editor de Formas (F12), Extrusão, Varredura 2 Trilhos, Torno/Spin, Trançado, Gerador de Texturas e pincéis interativos de Escultura 3D, ou importe malhas STL, OBJ, IGES, STEP e arquivos legados .art / .rlf em modo somente leitura.",
    p2Tag3: "5 Pincéis de Escultura",
    p3Title: "Estratégias CAM 2.5D e 3D",
    p3Body: "Programe Perfil 2D com rampas suaves/helicoidais, entrada/saída lateral e pontes 2D/3D; Cavidades (Pocket) Offset, Adaptativa ou Raster com proteção de ilhas; V-Carve com subida em cantos; Furação simples e pica-pau; Acabamento 3D; Desbaste Z-Level; Usinagem de Características e Roundover 2D.",
    p3Tag5: "Banco SQLite de Fresas",
    p4Title: "Simulação Dexel e Pós-Processadores",
    p4Body: "Confira cada corte antes de ir para a CNC com simulação sólida 3D Dexel rápida ou animada, remoção de sobras, Relevo da Simulação, Toolpath Sanity Checker, ajuste de arcos G2/G3 e pós-processadores .degpost personalizáveis para GRBL, Mach3, LinuxCNC, Syntec e G-Code Genérico.",
    p4Tag5: "Impressão PDF 1:1 Ladrilhada",
    interopKicker: "Interoperabilidade e Migração",
    interopTitle: "Traga seu acervo legado .art e .rlf para o DegMill",
    interopSub: "Seus projetos pertencem a você. Abra arquivos legados .art e relevos 3D .rlf em modo somente leitura, selecione cada componente no Assistente de Importação e siga trabalhando nativamente em .deg.",
    interopItem1Title: "Importação Seletiva de Projetos .art (Somente Leitura)",
    interopItem1Body: "Recupera dimensões da chapa, camadas vetoriais 2D, matrizes de relevo 3D e percursos compatíveis pelo Assistente guiado.",
    interopItem2Title: "Relevos 3D Avulsos em .rlf",
    interopItem2Body: "Carrega mapas de altura .rlf direto na pilha Frente/Verso do DegMill para esculpir, combinar camadas e gerar percursos 3D.",
    interopItem3Title: "Futuro Aberto no Formato Nativo .deg",
    interopItem3Body: "Confira vetores, altura Z do relevo e Z-Zero e salve em um projeto .deg portátil, livre de sistemas antigos ou proprietários.",
    interopBtn: "Ver Guia de Migração no Manual",
    interopNote: "Interoperabilidade somente leitura — confira os dados antes de salvar como .deg.",
    interopCaption: "Assistente de Importação .art — importe seletivamente Dimensões da Chapa, Vetores 2D, Relevos 3D e Percursos CNC.",
    wfKicker: "Fluxo na Oficina",
    wfTitle: "Da configuração do bloco ao G-code simulado em quatro passos",
    wfSub: "Cada projeto fica salvo em um único arquivo .deg portátil com Desfazer/Refazer universal em 2D, 3D e CAM.",
    w1Title: "1. Bloco e Origem",
    w1Body: "Defina dimensões do material, origem XY (Centro ou Canto Inferior Esquerdo), Z zero (Topo ou Mesa), unidade (mm/in) e resolução.",
    w2Title: "2. Vetores ou Relevo 3D",
    w2Body: "Desenhe ou importe DXF/SVG, vetorize imagens, crie relevos multicamadas, importe modelos STL/STEP ou migre acervos legados .art / .rlf da oficina (somente leitura) para o formato nativo .deg.",
    w3Title: "3. Percursos CAM",
    w3Body: "Escolha fresas no banco SQLite e calcule passes 2D, V-Carve, Furação ou desbaste e acabamento 3D.",
    w4Title: "4. Simular e Exportar G-Code",
    w4Body: "Valide Safe Z, limites e remoção sólida na simulação Dexel e exporte o programa para GRBL, Mach3 ou LinuxCNC.",
    dlKicker: "Lançamentos",
    dlTitle: "Baixar DegMill v1.0.0",
    dlSub: "Pacotes portáteis e independentes para Linux, Windows e macOS publicados no GitHub Releases com somas SHA-256.",
    dlLinuxTitle: "Linux (x86_64)",
    dlLinuxDesc: "AppImage universal, pacote .deb e repositório APT (Ubuntu/Debian/LinuxCNC), e pacote portátil .tar.gz com Qt 6, OpenCASCADE e pós-processadores .degpost.",
    dlWinTitle: "Windows (x64)",
    dlWinDesc: "Instalador Windows x64 (.exe) e pacote portátil .zip com runtimes MSVC e OpenMP, Qt 6, OpenCASCADE e pós-processadores .degpost prontos para uso.",
    dlMacTitle: "macOS (Apple Silicon)",
    dlMacDesc: "Pacote portátil .app sem assinatura (Experimental / Testado pela Comunidade — compilado e validado por testes no CI, aguardando verificação em Mac físico; relatos são bem-vindos no GitHub).",
    dlExperimental: "Experimental",
    dlRecommended: "Seu Sistema",
    dlLinuxDebBtn: "Baixar .deb (Ubuntu/Debian)",
    dlLinuxAppImageBtn: "Baixar .AppImage (Outras Distros)",
    dlLinuxTarBtn: "Baixar .tar.gz Portátil",
    dlWinBtn: "Baixar .zip (Windows x64)",
    dlWinExeBtn: "Baixar Instalador (.exe)",
    dlWinZipBtn: "Baixar .zip Portátil",
    dlMacBtn: "Baixar .zip (macOS arm64)",
    dlShaLink: "SHA256SUMS.txt (v1.0.0)",
    dlAllReleasesLink: "Todos os Lançamentos no GitHub",
    verifySummary: "Verificação SHA-256 (SHA256SUMS.txt) e Notas de Primeira Execução (Windows / macOS)",
    verifySha: "Todo lançamento inclui o arquivo SHA256SUMS.txt para conferência local de integridade (no PowerShell do Windows: Get-FileHash DegMill-1.0.0-windows-x64.zip -Algorithm SHA256, ou sha256sum -c SHA256SUMS.txt no Linux/macOS).",
    verifyWin: "Windows SmartScreen: como projetos comunitários GPL não usam certificado comercial pago EV Code Signing, o Microsoft Defender SmartScreen pode exibir um aviso inicial. Após conferir o hash SHA-256, clique em Mais informações → Executar assim mesmo.",
    verifyMac: "macOS Gatekeeper: no macOS, pacotes .app open-source sem notarização comercial exigem abrir via Clique Direito → Abrir na primeira vez, ou limpar o atributo de quarentena no Terminal: xattr -dr com.apple.quarantine DegMill.app.",
    aptSummary: "Repositório APT Ubuntu / Debian / LinuxCNC (Atualizações Automáticas)",
    aptIntro: "Adicione o repositório APT assinado do DegMill uma única vez para instalar e receber atualizações automáticas via sudo apt update && sudo apt upgrade:",
    aptNote: "Pacotes .deb avulsos e arquivos portáteis .tar.gz também são publicados no GitHub Releases.",
    comKicker: "Código Aberto e Segurança",
    comTitle: "Documentação, Comunidade e Responsabilidade CNC",
    comSub: "Software livre sob GNU GPL v3.0 ou posterior — estude o código, personalize pós-processadores ou contribua com o projeto.",
    comCard1Title: "Manual, Código-Fonte e Discussões",
    comCard1Body: "Consulte o Manual do Usuário modular parâmetro a parâmetro com busca instantânea, explore o código C++20, compartilhe presets .degpost ou abra relatos no GitHub.",
    comBtnManual: "Abrir Manual do Usuário",
    comBtnRepo: "Repositório GitHub",
    comBtnDiscuss: "Discussões",
    comCard2Title: "Segurança CNC e Isenção de Garantia (AS IS)",
    comCard2Body: "Distribuído sob GNU GPL v3.0 ou posterior sem garantias (Seções 15 e 16). Usinagem CNC envolve ferramentas cortantes em alta rotação — sempre confira percursos, avanços, RPM, Safe Z, fixação e faça um teste no ar (dry run) antes de cortar material.",
    supPageTitle: "Apoiar o DegMill — Apoio Voluntário Open Source",
    supBackBtn: "← Voltar para o DegMill",
    supKicker: "Apoio Voluntário",
    supTitle: "Apoie o Projeto em Desenvolvimento",
    supSub: "O DegMill é livre e gratuito para sempre. Pague um café para o desenvolvedor ou contribua para manter o desenvolvimento e os testes multiplataforma.",
    supSponsorsTitle: "GitHub Sponsors",
    supSponsorsBody: "Patrocínio recorrente ou pontual diretamente pelo repositório oficial no GitHub.",
    supSponsorsBtn: "Apoiar no GitHub Sponsors",
    supKofiTitle: "Ko-fi (Pague um Café)",
    supKofiBody: "Pague um café para o desenvolvedor internacionalmente com cartão.",
    supKofiBtn: "Pagar um café no Ko-fi",
    supPixTitle: "Brasil (Pix)",
    supPixBody: "Apoio rápido via Pix em reais pela Stripe, sem taxas internacionais.",
    supPixBtn: "Apoiar via Pix",
    supCryptoTitle: "Crypto (MetaMask / EVM)",
    supCryptoBody: "Contribuição voluntária em cripto para o endereço EVM dedicado do DegMill.",
    supCryptoBtn: "Copiar Endereço",
    supCryptoCopied: "Copiado",
    supCryptoCopyFailed: "Falha ao copiar",
    supPageNote: "O DegMill não possui assinaturas, popups insistentes nem planos pagos. Todo apoio é 100% voluntário.",
    supPreviewNote: "Link em breve",
    privPageTitle: "Política de Privacidade — DegMill",
    privKicker: "Privacidade e Zero Telemetria",
    privTitle: "Política de Privacidade",
    privSub: "O DegMill funciona de forma local e offline por padrão. Abaixo está o resumo claro de como dados são tratados no aplicativo desktop, neste site e nas plataformas opcionais de pagamento.",
    privS1Title: "1. Software Desktop DegMill (100% Offline)",
    privS1Body: "O aplicativo desktop DegMill opera totalmente offline e não possui telemetria em segundo plano, envio automático de falhas, verificação online de licença ou rastreamento de uso. Seus projetos CAD/CAM, vetores, relevos, banco de fresas e arquivos G-code permanecem exclusivamente no seu computador. Links externos (Manual, Site, Apoio ou GitHub Issues) só são abertos no navegador mediante clique explícito.",
    privS2Title: "2. Site e Manual Online (GitHub Pages)",
    privS2Body: "Este site estático e o manual online são hospedados no GitHub Pages. Eles não utilizam rastreadores publicitários, scripts de analytics de terceiros nem cookies de rastreamento. Seu navegador pode guardar apenas a preferência local de idioma (degmill_lang) no localStorage para lembrar sua escolha. A infraestrutura do GitHub Pages pode registrar logs padrão de acesso HTTP (como endereço IP e user-agent) conforme a Política de Privacidade do GitHub.",
    privS3Title: "3. Apoio Voluntário e Pagamentos (Stripe / Ko-fi)",
    privS3Body: "Caso você opte por enviar uma gorjeta voluntária pontual pelas plataformas listadas na página de Apoio (como Stripe Payment Links ou Ko-fi), os dados do pagamento (como nome, e-mail para entrega de recibo, forma de pagamento ou dados do Pix) são coletados e processados diretamente por esses provedores sob suas próprias políticas de privacidade e segurança. O DegMill nunca recebe nem armazena números completos de cartão ou credenciais bancárias. Dados mínimos da transação fornecidos pelo processador (como nome de exibição, e-mail, valor e identificador do recibo) são usados exclusivamente para emissão de comprovantes, prevenção a fraudes, obrigações fiscais/contábeis ou atendimento a dúvidas e reembolsos, nunca sendo vendidos ou compartilhados para marketing.",
    privS4Title: "4. Segurança, Retenção e Contato",
    privS4Body: "O processamento financeiro utiliza infraestrutura compatível com PCI-DSS (Stripe / Ko-fi) com criptografia TLS. Para dúvidas sobre privacidade, recibos ou solicitações de estorno/dados, entre em contato pelo e-mail de suporte exibido no comprovante do pagamento ou abra uma solicitação no repositório oficial no GitHub.",
    privUpdated: "Última atualização: Dezembro de 2026 • Projeto DegPlus / DegMill",
    termsPageTitle: "Termos de Uso — DegMill",
    termsKicker: "Licença e Termos",
    termsTitle: "Termos de Uso",
    termsSub: "Termos aplicáveis ao uso do software livre DegMill, sua documentação online e eventuais apoios voluntários.",
    termsS1Title: "1. Licença Open Source (GNU GPL v3+)",
    termsS1Body: "O código-fonte e os pacotes compilados do DegMill são distribuídos gratuitamente sob a licença GNU General Public License v3.0 ou posterior (GPL-3.0-or-later). Você é livre para usar, estudar, modificar e redistribuir o software conforme os termos da GPL v3. O manual online e o conteúdo deste site são disponibilizados para consulta informativa e educacional.",
    termsS2Title: "2. Isenção de Garantia e Responsabilidade CNC (AS IS)",
    termsS2Body: "Nos termos das Seções 15 e 16 da GNU General Public License v3, o DegMill é fornecido \"NO ESTADO EM QUE SE ENCONTRA\" (AS IS), sem garantias de qualquer tipo, expressas ou implícitas. A usinagem CNC envolve fresas em alta rotação e eixos móveis. Você é o único responsável por conferir todos os percursos, avanços, mergulhos, RPM, Safe Z, fixação da peça e o G-code antes de executar na máquina física, realizando simulações e testes a seco (air-cut).",
    termsS3Title: "3. Gorjetas Voluntárias e Reembolsos",
    termsS3Body: "Qualquer pagamento realizado pelos links da página de Apoio (como Ko-fi, Stripe Payment Links ou transferências EVM) constitui uma gorjeta voluntária pontual de apreço pelo desenvolvimento contínuo do software gratuito e de sua documentação pública. Esses apoios não são venda de licença, assinatura, contrato de suporte comercial nem doação dedutível de entidade filantrópica, e não conferem recursos exclusivos ou SLA. Em caso de cobrança duplicada ou engano via Stripe ou Ko-fi, entre em contato pelo e-mail de suporte exibido no recibo em até 7 dias para análise e estorno.",
    termsS4Title: "4. Marcas e Contato",
    termsS4Body: "O uso do nome e da marca DegMill segue TRADEMARKS.md. Dúvidas técnicas, relatos de bugs e pedidos de suporte podem ser enviados pelo GitHub Issues ou pelo contato de suporte exibido no recibo do pagamento.",
    termsUpdated: "Última atualização: Dezembro de 2026 • Projeto DegPlus / DegMill",
    legalBtnIssues: "GitHub Issues (Suporte)",
    footerLeft: "Copyright (C) 2026 DegPlus • DegMill v1.0.0 • GNU GPL-3.0-or-later",
    footerPrivacy: "Privacidade",
    footerTerms: "Termos",
    footerContrib: "Contribuir",
    footerTrademarks: "Marcas e Forks"
  },
  es: {
    navCapabilities: "Capacidades",
    navWorkflow: "Flujo",
    navManual: "Manual",
    navDownloads: "Descargas",
    navSupport: "Apoyar",
    navCta: "Descargar",
    heroEyebrow: "v1.0.0 • Código Abierto GNU GPL v3+",
    heroTitle: "CAD/CAM 2.5D y 3D de Precisión. Abierto para Todos.",
    heroLead: "Vectores 2D, escultura de relieve 3D, trayectorias CAM y simulación sólida Dexel en tiempo real en C++20.",
    ctaPrimary: "Descargar v1.0.0",
    ctaDownloadLinux: "Descargar para Linux (.deb)",
    ctaDownloadWindows: "Descargar para Windows (x64)",
    ctaDownloadWindowsExe: "Descargar Instalador (.exe)",
    ctaDownloadMac: "Descargar para macOS (.zip)",
    ctaManual: "Manual de Usuario",
    ctaSource: "Código Fuente",
    heroMeta: "Linux • Windows • macOS • Inglés, Portugués (BR), Español",
    shotLabelDark: "Espacio Dark Studio",
    shotLabelLight: "Espacio Modo Claro",
    shotLabelSim: "Simulación Sólida 3D Dexel",
    spec1Label: "Arquitectura",
    spec1Val: "C++20 & Qt 6 Nativos",
    spec2Label: "Geometría & 3D",
    spec2Val: "Clipper2 & OpenCASCADE",
    spec3Label: "Simulación",
    spec3Val: "Stock Sólido Dexel 3D",
    spec4Label: "Controladores",
    spec4Val: "12 Presets .degpost",
    spec5Label: "Licencia",
    capKicker: "Ingeniería Principal",
    capTitle: "Desde el diseño vectorial hasta el G-code verificado en un solo entorno",
    capSub: "Pensado para carpinteros CNC, lutiers, rotulistas y makers que buscan control total sobre geometría, relieves y trayectorias.",
    p1Title: "CAD Vectorial 2D y Edición de Nodos",
    p1Body: "Dibuja líneas, polilíneas, arcos, polígonos, estrellas, curvas Bézier cúbicas y texto con fuentes TrueType o fuentes Hershey de trazo único integradas. Limpia vectores con Edición de Nodos (N), Vector Doctor, Offsets/Booleanas Clipper2, Chaflanes Dog-Bone/T-Bone, Trim, Nesting y Envolvente.",
    p1Tag2: "Edición de Nodos (N)",
    p1Tag4: "Nesting Automático",
    p1Tag5: "Biblioteca Vectorial",
    p2Title: "Modelado Heightfield y Escultura 3D",
    p2Body: "Modela relieves 3D Frente y Dorso desde vectores o imágenes en escala de grises. Usa Editor de Formas (F12), Extrusión, Barrido 2 Rieles, Torno/Spin, Tejido, Generador de Texturas y pinceles interactivos de Escultura 3D, o importa mallas STL, OBJ, IGES, STEP y archivos legados .art / .rlf de solo lectura.",
    p2Tag3: "5 Pinceles de Escultura",
    p3Title: "Estrategias CAM 2.5D y 3D",
    p3Body: "Programa Perfilado 2D con rampas suaves/helicoidales, entrada/salida y puentes 2D/3D; Cajeras Offset, Adaptativa o Raster con protección de islas; V-Carve con elevación en esquinas; Taladrado simple y escalonado; Acabado 3D; Desbaste Z-Level; Características y Roundover 2D.",
    p3Tag5: "Base SQLite de Fresas",
    p4Title: "Simulación Dexel y Posprocesadores",
    p4Body: "Verifica cada corte antes de mecanizar con simulación sólida 3D Dexel rápida o animada, eliminación de retales, Relieve desde Simulación, Toolpath Sanity Checker, ajuste de arcos G2/G3 y posprocesadores .degpost para GRBL, Mach3, LinuxCNC, Syntec y G-Code Genérico.",
    p4Tag5: "Impresión PDF 1:1 en Mosaico",
    interopKicker: "Interoperabilidad y Migración",
    interopTitle: "Trae tu biblioteca legada .art y .rlf a DegMill",
    interopSub: "Tus diseños te pertenecen. Abre proyectos legados .art y relieves 3D .rlf en modo solo lectura, elige cada componente en el Asistente de Importación y sigue trabajando en formato nativo .deg.",
    interopItem1Title: "Importación Selectiva de Proyectos .art (Solo Lectura)",
    interopItem1Body: "Recupera dimensiones de hoja, capas vectoriales 2D, matrices de relieve 3D y trayectorias compatibles mediante el Asistente guiado.",
    interopItem2Title: "Relieves 3D Independientes .rlf",
    interopItem2Body: "Carga mapas de altura .rlf directamente en la pila Frente/Dorso de DegMill para esculpir, combinar capas y mecanizar en 3D.",
    interopItem3Title: "Futuro Abierto en Formato Nativo .deg",
    interopItem3Body: "Inspecciona vectores, altura Z del relieve y Cero Z, y guarda un proyecto .deg portátil libre de formatos cerrados.",
    interopBtn: "Ver Guía de Migración en el Manual",
    interopNote: "Interoperabilidad solo lectura — inspecciona los datos antes de guardar como .deg.",
    interopCaption: "Asistente de Importación .art — importa selectivamente Dimensiones, Vectores 2D, Relieves 3D y Trayectorias CNC.",
    wfKicker: "Flujo de Taller",
    wfTitle: "De la configuración del bloque al G-code simulado en cuatro pasos",
    wfSub: "Cada proyecto se guarda en un único archivo .deg portátil con Deshacer/Rehacer universal en 2D, 3D y CAM.",
    w1Title: "1. Bloque y Origen",
    w1Body: "Define dimensiones del material, origen XY (Centro o Esquina Inferior Izquierda), Z cero (Superior o Mesa), unidades (mm/in) y resolución.",
    w2Title: "2. Vectores o Relieve 3D",
    w2Body: "Dibuja o importa DXF/SVG, vectoriza imágenes, crea relieves multicapa, importa modelos STL/STEP o migra bibliotecas legadas .art / .rlf del taller (solo lectura) al formato nativo .deg.",
    w3Title: "3. Trayectorias CAM",
    w3Body: "Elige fresas de tu base SQLite y calcula pasadas 2D, V-Carve, Taladrado o desbaste y acabado 3D.",
    w4Title: "4. Simular y Exportar G-Code",
    w4Body: "Verifica Safe Z, límites y eliminación de material en Dexel y exporta G-code para GRBL, Mach3 o LinuxCNC.",
    dlKicker: "Lanzamientos",
    dlTitle: "Descargar DegMill v1.0.0",
    dlSub: "Paquetes portátiles e independientes para Linux, Windows y macOS publicados en GitHub Releases con sumas SHA-256.",
    dlLinuxTitle: "Linux (x86_64)",
    dlLinuxDesc: "AppImage universal, paquete .deb y repositorio APT (Ubuntu/Debian/LinuxCNC), y paquete portátil .tar.gz con Qt 6, OpenCASCADE y posprocesadores .degpost.",
    dlWinTitle: "Windows (x64)",
    dlWinDesc: "Instalador Windows x64 (.exe) y archivo portátil .zip con runtimes MSVC y OpenMP, Qt 6, OpenCASCADE y posprocesadores .degpost listos para usar.",
    dlMacTitle: "macOS (Apple Silicon)",
    dlMacDesc: "Paquete portátil .app sin firma (Experimental / Probado por la Comunidad — compilado y validado con pruebas en CI, pendiente de verificación en Mac físico; comentarios bienvenidos en GitHub).",
    dlExperimental: "Experimental",
    dlRecommended: "Tu Sistema",
    dlLinuxDebBtn: "Descargar .deb (Ubuntu/Debian)",
    dlLinuxAppImageBtn: "Descargar .AppImage (Otras Distros)",
    dlLinuxTarBtn: "Descargar .tar.gz Portátil",
    dlWinBtn: "Descargar .zip (Windows x64)",
    dlWinExeBtn: "Descargar Instalador (.exe)",
    dlWinZipBtn: "Descargar .zip Portátil",
    dlMacBtn: "Descargar .zip (macOS arm64)",
    dlShaLink: "SHA256SUMS.txt (v1.0.0)",
    dlAllReleasesLink: "Todos los Lanzamientos en GitHub",
    verifySummary: "Comprobación SHA-256 (SHA256SUMS.txt) y Notas de Primer Inicio (Windows / macOS)",
    verifySha: "Cada lanzamiento incluye SHA256SUMS.txt para verificar la integridad del archivo localmente (en Windows PowerShell: Get-FileHash DegMill-1.0.0-windows-x64.zip -Algorithm SHA256, o sha256sum -c SHA256SUMS.txt en Linux/macOS).",
    verifyWin: "Windows SmartScreen: dado que los proyectos GPL independientes no utilizan un certificado comercial EV Code Signing, Microsoft Defender SmartScreen puede mostrar una advertencia inicial. Tras comprobar el hash SHA-256, pulsa Más información → Ejecutar de todas formas.",
    verifyMac: "macOS Gatekeeper: en macOS, los paquetes .app de código abierto sin notarización comercial requieren abrir mediante Clic Derecho → Abrir la primera vez, o limpiar el atributo de cuarentena en Terminal: xattr -dr com.apple.quarantine DegMill.app.",
    aptSummary: "Repositorio APT Ubuntu / Debian / LinuxCNC (Actualizaciones Automáticas)",
    aptIntro: "Agrega el repositorio APT firmado de DegMill una sola vez para instalar y recibir actualizaciones automáticas mediante sudo apt update && sudo apt upgrade:",
    aptNote: "También se publican paquetes .deb independientes y archivos portátiles .tar.gz en GitHub Releases.",
    comKicker: "Código Abierto y Seguridad",
    comTitle: "Documentación, Comunidad y Responsabilidad CNC",
    comSub: "Software libre bajo GNU GPL v3.0 o posterior — estudia el código, personaliza posprocesadores o contribuye.",
    comCard1Title: "Manual, Código Fuente y Debates",
    comCard1Body: "Consulta el Manual de Usuario modular parámetro a parámetro con búsqueda instantánea, explora el código C++20, comparte presets .degpost o abre informes en GitHub.",
    comBtnManual: "Abrir Manual de Usuario",
    comBtnRepo: "Repositorio GitHub",
    comBtnDiscuss: "Debates",
    comCard2Title: "Seguridad CNC y Exención de Garantía (AS IS)",
    comCard2Body: "Distribuido bajo GNU GPL v3.0 o posterior sin garantías (Secciones 15 y 16). El mecanizado CNC implica fresas giratorias de alta velocidad — verifica siempre trayectorias, avances, RPM, Safe Z, sujeción y haz una prueba en vacío antes de cortar material.",
    supPageTitle: "Apoyar a DegMill — Apoyo Voluntario Open Source",
    supBackBtn: "← Volver a DegMill",
    supKicker: "Apoyo Voluntario",
    supTitle: "Apoya el Desarrollo Continuo",
    supSub: "DegMill es gratuito para siempre. Invítale un café al desarrollador o patrocina el mantenimiento y las pruebas multiplataforma.",
    supSponsorsTitle: "GitHub Sponsors",
    supSponsorsBody: "Patrocinio mensual o puntual directamente desde el repositorio oficial en GitHub.",
    supSponsorsBtn: "Patrocinar en GitHub",
    supKofiTitle: "Ko-fi (Invita un Café)",
    supKofiBody: "Apoya a DegMill internacionalmente con contribuciones rápidas en Ko-fi.",
    supKofiBtn: "Invitar un café en Ko-fi",
    supPixTitle: "Brasil (Pix)",
    supPixBody: "Apoyo rápido vía Pix en reales (BRL) a través de Stripe.",
    supPixBtn: "Apoyar vía Pix",
    supCryptoTitle: "Crypto (MetaMask / EVM)",
    supCryptoBody: "Contribuciones voluntarias en cripto a la cartera EVM dedicada de DegMill.",
    supCryptoBtn: "Copiar Dirección",
    supCryptoCopied: "Copiado",
    supCryptoCopyFailed: "Error al copiar",
    supPageNote: "DegMill no tiene suscripciones, avisos intrusivos ni funciones de pago. Todo apoyo es 100% voluntario.",
    supPreviewNote: "Enlace próximamente",
    privPageTitle: "Política de Privacidad — DegMill",
    privKicker: "Privacidad y Cero Telemetría",
    privTitle: "Política de Privacidad",
    privSub: "DegMill funciona de forma local y sin conexión por diseño. A continuación se resume cómo se gestionan los datos en la aplicación de escritorio, este sitio web y las plataformas opcionales de pago.",
    privS1Title: "1. Software de Escritorio DegMill (100% Offline)",
    privS1Body: "La aplicación de escritorio DegMill funciona completamente sin conexión y no incluye telemetría en segundo plano, servidores de fallos, activación en línea ni seguimiento de uso. Tus proyectos CAD/CAM, vectores, relieves, base de fresas y archivos G-code permanecen únicamente en tu equipo. Los enlaces externos (Manual, Sitio Web, Apoyo o GitHub Issues) solo se abren cuando haces clic explícitamente.",
    privS2Title: "2. Sitio Web y Manual en Línea (GitHub Pages)",
    privS2Body: "Este sitio estático y el manual en línea están alojados en GitHub Pages. No utilizan rastreadores publicitarios, analíticas de terceros ni cookies de seguimiento. Tu navegador puede guardar únicamente tu preferencia de idioma (degmill_lang) de forma local en localStorage. La infraestructura de GitHub Pages puede registrar metadatos HTTP estándar conforme a la Política de Privacidad de GitHub.",
    privS3Title: "3. Apoyo Voluntario y Procesamiento de Pagos (Stripe / Ko-fi)",
    privS3Body: "Si decides enviar una propina voluntaria puntual mediante las plataformas enlazadas en la página de Apoyo (como Stripe Payment Links o Ko-fi), los datos de pago (como nombre, correo para envío del recibo, método de pago o datos de Pix) son recopilados y procesados directamente por dichos proveedores bajo sus propias políticas de privacidad y seguridad. DegMill nunca ve ni almacena números completos de tarjeta ni credenciales bancarias. Los metadatos mínimos proporcionados por el procesador (nombre visible, correo, importe e identificador de recibo) se usan únicamente para emitir comprobantes, prevenir fraudes, cumplir obligaciones fiscales/contables o atender consultas y reembolsos, sin venderse ni compartirse para marketing.",
    privS4Title: "4. Seguridad, Conservación y Contacto",
    privS4Body: "El procesamiento de pagos utiliza infraestructura compatible con PCI-DSS (Stripe / Ko-fi) bajo cifrado TLS. Para consultas sobre privacidad, recibos o solicitudes de reembolso/datos, contacta al responsable mediante el correo de soporte mostrado en tu comprobante de pago o abre una consulta en el repositorio oficial en GitHub.",
    privUpdated: "Última actualización: Diciembre de 2026 • Proyecto DegPlus / DegMill",
    termsPageTitle: "Términos de Servicio — DegMill",
    termsKicker: "Licencia y Términos",
    termsTitle: "Términos de Servicio",
    termsSub: "Términos aplicables al uso del software libre DegMill, su documentación en línea y las propinas voluntarias opcionales.",
    termsS1Title: "1. Licencia Open Source (GNU GPL v3+)",
    termsS1Body: "El código fuente y los binarios compilados de DegMill se distribuyen gratuitamente bajo la licencia GNU General Public License v3.0 o posterior (GPL-3.0-or-later). Eres libre de usar, estudiar, modificar y redistribuir el software conforme a la licencia GPL v3. El manual en línea y el contenido del sitio se ofrecen con fines informativos y educativos.",
    termsS2Title: "2. Exención de Garantía y Responsabilidad CNC (AS IS)",
    termsS2Body: "De acuerdo con las Secciones 15 y 16 de la GNU General Public License v3, DegMill se proporciona \"TAL CUAL\" (AS IS), sin garantías de ningún tipo. El mecanizado CNC implica fresas giratorias de alta velocidad y ejes en movimiento. Eres el único responsable de verificar todas las trayectorias, avances, RPM, Safe Z, sujeción y programas G-code antes de ejecutar en maquinaria física, realizando pruebas en vacío.",
    termsS3Title: "3. Propinas Voluntarias y Reembolsos",
    termsS3Body: "Cualquier pago realizado mediante los enlaces de la página de Apoyo (Ko-fi, Stripe Payment Links o transferencias EVM) es una propina voluntaria puntual en agradecimiento por el mantenimiento continuo del software gratuito y su documentación técnica. No constituye compra de licencia, suscripción, contrato de soporte comercial ni donación deducible de entidad benéfica, y no otorga funciones exclusivas ni SLA. En caso de cobro duplicado o accidental vía Stripe o Ko-fi, escribe al correo de soporte que figura en tu recibo dentro de los 7 días siguientes para solicitar revisión y reembolso.",
    termsS4Title: "4. Marcas y Contacto",
    termsS4Body: "El uso del nombre y la marca DegMill se rige por TRADEMARKS.md. Las consultas técnicas, reportes de fallos y dudas de soporte pueden enviarse mediante GitHub Issues o el contacto de soporte indicado en el recibo del pago.",
    termsUpdated: "Última actualización: Diciembre de 2026 • Proyecto DegPlus / DegMill",
    legalBtnIssues: "GitHub Issues (Soporte)",
    footerLeft: "Copyright (C) 2026 DegPlus • DegMill v1.0.0 • GNU GPL-3.0-or-later",
    footerPrivacy: "Privacidad",
    footerTerms: "Términos",
    footerContrib: "Contribuir",
    footerTrademarks: "Marcas y Forks"
  }
};

function detectVisitorOs() {
  const ua = (navigator.userAgent || "").toLowerCase();
  const platform = ((navigator.userAgentData && navigator.userAgentData.platform) || navigator.platform || "").toLowerCase();
  const combined = ua + " " + platform;
  if (/(android|iphone|ipad|ipod|cros)/.test(combined)) return "";
  if (combined.includes("win")) return "windows";
  if (combined.includes("mac") || combined.includes("darwin")) return "macos";
  if (combined.includes("linux") || combined.includes("x11")) return "linux";
  return "";
}

function detectPreferredLanguage() {
  const list = Array.isArray(navigator.languages) && navigator.languages.length
    ? navigator.languages
    : [navigator.language || "en"];
  for (const raw of list) {
    const code = String(raw || "").toLowerCase();
    if (code.startsWith("pt")) return "pt";
    if (code.startsWith("es")) return "es";
    if (code.startsWith("en")) return "en";
  }
  return "en";
}

const SHOT_ORDER = ["dark", "light", "sim"];
const SHOT_META = {
  dark: {
    src: "./assets/screenshots/degmill-dark-workspace.png",
    labelKey: "shotLabelDark",
    alt: "DegMill Dark Studio 2D Vector and 3D Relief Workspace"
  },
  light: {
    src: "./assets/screenshots/degmill-light-workspace.png",
    labelKey: "shotLabelLight",
    alt: "DegMill Light Mode 2D Vector and 3D Relief Workspace"
  },
  sim: {
    src: "./assets/screenshots/degmill-3d-simulation.png",
    labelKey: "shotLabelSim",
    alt: "DegMill 3D Dexel Solid Machining Simulation"
  }
};

let activeShotMode = "dark";
let activeLang = "en";
let showcaseTimer = null;

const DEFAULT_RELEASE_VERSION = "1.0.0";
let activeReleaseInfo = {
  version: DEFAULT_RELEASE_VERSION,
  tag: `v${DEFAULT_RELEASE_VERSION}`,
  assets: {
    [`degmill_${DEFAULT_RELEASE_VERSION}_amd64.deb`]: `https://github.com/degplus/DegMill/releases/download/v${DEFAULT_RELEASE_VERSION}/degmill_${DEFAULT_RELEASE_VERSION}_amd64.deb`,
    [`DegMill-${DEFAULT_RELEASE_VERSION}-linux-x86_64.tar.gz`]: `https://github.com/degplus/DegMill/releases/download/v${DEFAULT_RELEASE_VERSION}/DegMill-${DEFAULT_RELEASE_VERSION}-linux-x86_64.tar.gz`,
    [`DegMill-${DEFAULT_RELEASE_VERSION}-windows-x64.zip`]: `https://github.com/degplus/DegMill/releases/download/v${DEFAULT_RELEASE_VERSION}/DegMill-${DEFAULT_RELEASE_VERSION}-windows-x64.zip`,
    [`DegMill-${DEFAULT_RELEASE_VERSION}-macos.zip`]: `https://github.com/degplus/DegMill/releases/download/v${DEFAULT_RELEASE_VERSION}/DegMill-${DEFAULT_RELEASE_VERSION}-macos.zip`,
    "SHA256SUMS.txt": `https://github.com/degplus/DegMill/releases/download/v${DEFAULT_RELEASE_VERSION}/SHA256SUMS.txt`
  }
};

function releaseAssetUrl(fileName) {
  if (activeReleaseInfo.assets && activeReleaseInfo.assets[fileName]) {
    return activeReleaseInfo.assets[fileName];
  }
  return `https://github.com/degplus/DegMill/releases/download/${encodeURIComponent(activeReleaseInfo.tag)}/${encodeURIComponent(fileName)}`;
}

function applyReleaseMetadata(dict) {
  const ver = activeReleaseInfo.version || DEFAULT_RELEASE_VERSION;
  const tag = activeReleaseInfo.tag || `v${ver}`;
  const assets = activeReleaseInfo.assets || {};
  const replaceVer = (text) => String(text || "").replaceAll("v1.0.0", tag).replaceAll("1.0.0", ver);

  document.querySelectorAll("[data-i18n]").forEach((el) => {
    const key = el.getAttribute("data-i18n");
    if (!dict[key]) return;
    if (key === "heroEyebrow" || key === "ctaPrimary" || key === "dlTitle" || key === "dlShaLink" || key === "verifySha" || key === "footerLeft") {
      el.textContent = replaceVer(dict[key]);
    }
  });

  const debName = `degmill_${ver}_amd64.deb`;
  const appImageName = `DegMill-${ver}-linux-x86_64.AppImage`;
  const tarName = `DegMill-${ver}-linux-x86_64.tar.gz`;
  const winExeName = `DegMill-${ver}-windows-x64-setup.exe`;
  const winZipName = `DegMill-${ver}-windows-x64.zip`;
  const macZipName = `DegMill-${ver}-macos.zip`;

  const hasAppImage = Boolean(assets[appImageName]);
  const hasWinExe = Boolean(assets[winExeName]);

  const linuxDebEl = document.getElementById("dl-linux-deb");
  if (linuxDebEl) linuxDebEl.href = releaseAssetUrl(debName);

  const linuxAppImageEl = document.getElementById("dl-linux-appimage");
  if (linuxAppImageEl) {
    linuxAppImageEl.hidden = !hasAppImage;
    if (hasAppImage) linuxAppImageEl.href = releaseAssetUrl(appImageName);
  }

  const linuxTarEl = document.getElementById("dl-linux-tar");
  if (linuxTarEl) linuxTarEl.href = releaseAssetUrl(tarName);

  const winPrimaryEl = document.getElementById("dl-win-primary");
  const winSecondaryEl = document.getElementById("dl-win-secondary");
  if (winPrimaryEl) {
    if (hasWinExe) {
      winPrimaryEl.textContent = dict.dlWinExeBtn || dict.dlWinBtn;
      winPrimaryEl.href = releaseAssetUrl(winExeName);
      if (winSecondaryEl) {
        winSecondaryEl.hidden = false;
        winSecondaryEl.textContent = dict.dlWinZipBtn || dict.dlWinBtn;
        winSecondaryEl.href = releaseAssetUrl(winZipName);
      }
    } else {
      winPrimaryEl.textContent = dict.dlWinBtn;
      winPrimaryEl.href = releaseAssetUrl(winZipName);
      if (winSecondaryEl) winSecondaryEl.hidden = true;
    }
  }

  const macEl = document.getElementById("dl-mac-primary");
  if (macEl) macEl.href = releaseAssetUrl(macZipName);

  const shaEl = document.getElementById("dl-sha-link");
  if (shaEl) shaEl.href = releaseAssetUrl("SHA256SUMS.txt");

  const os = detectVisitorOs();
  const primaryCta = document.getElementById("hero-primary-cta");
  if (primaryCta) {
    if (os === "linux") {
      primaryCta.textContent = dict.ctaDownloadLinux;
      primaryCta.href = releaseAssetUrl(debName);
    } else if (os === "windows") {
      primaryCta.textContent = hasWinExe ? (dict.ctaDownloadWindowsExe || dict.ctaDownloadWindows) : dict.ctaDownloadWindows;
      primaryCta.href = hasWinExe ? releaseAssetUrl(winExeName) : releaseAssetUrl(winZipName);
    } else if (os === "macos") {
      primaryCta.textContent = dict.ctaDownloadMac;
      primaryCta.href = releaseAssetUrl(macZipName);
    } else {
      primaryCta.textContent = replaceVer(dict.ctaPrimary);
      primaryCta.href = "#downloads";
    }
  }
}

async function hydrateLatestRelease() {
  const cacheKey = "degmill_latest_release_v1";
  const applyPayload = (payload) => {
    if (!payload || !payload.tag_name || !Array.isArray(payload.assets)) return false;
    const tag = String(payload.tag_name).trim();
    const version = tag.replace(/^v/i, "");
    const assets = {};
    payload.assets.forEach((item) => {
      if (item && item.name && item.browser_download_url) {
        assets[item.name] = item.browser_download_url;
      }
    });
    activeReleaseInfo = { version, tag, assets };
    applyReleaseMetadata(SITE_I18N[activeLang] || SITE_I18N.en);
    return true;
  };

  try {
    const cached = sessionStorage.getItem(cacheKey);
    if (cached && applyPayload(JSON.parse(cached))) return;
  } catch (_) {}

  if (typeof fetch !== "function") return;
  try {
    const res = await fetch("https://api.github.com/repos/degplus/DegMill/releases/latest", {
      headers: { Accept: "application/vnd.github+json" }
    });
    if (!res.ok) return;
    const data = await res.json();
    if (applyPayload(data)) {
      try { sessionStorage.setItem(cacheKey, JSON.stringify(data)); } catch (_) {}
    }
  } catch (_) {}
}

function prefersReducedMotion() {
  return Boolean(window.matchMedia && window.matchMedia("(prefers-reduced-motion: reduce)").matches);
}

function updateShowcase(mode, animateFade) {
  activeShotMode = SHOT_META[mode] ? mode : "dark";
  const meta = SHOT_META[activeShotMode];
  const img = document.getElementById("showcase-img");
  const dict = SITE_I18N[activeLang] || SITE_I18N.en;

  if (img) {
    const useFade = Boolean(animateFade) && !prefersReducedMotion();
    if (useFade && img.getAttribute("src") !== meta.src) {
      img.classList.add("is-fading");
      setTimeout(() => {
        img.src = meta.src;
        img.alt = meta.alt;
        img.classList.remove("is-fading");
      }, 130);
    } else {
      img.src = meta.src;
      img.alt = meta.alt;
      img.classList.remove("is-fading");
    }
  }
  document.querySelectorAll("[data-shot]").forEach((btn) => {
    const key = btn.getAttribute("data-shot");
    const active = key === activeShotMode;
    btn.classList.toggle("active", active);
    btn.setAttribute("aria-pressed", active ? "true" : "false");
    if (SHOT_META[key] && dict[SHOT_META[key].labelKey]) {
      btn.setAttribute("aria-label", dict[SHOT_META[key].labelKey]);
    }
  });
}

function stopShowcaseAutoplay() {
  if (showcaseTimer !== null) {
    clearInterval(showcaseTimer);
    showcaseTimer = null;
  }
}

function startShowcaseAutoplay() {
  stopShowcaseAutoplay();
  showcaseTimer = setInterval(() => {
    const idx = SHOT_ORDER.indexOf(activeShotMode);
    const nextMode = SHOT_ORDER[(idx + 1) % SHOT_ORDER.length];
    updateShowcase(nextMode, true);
  }, 5000);
}

function applyLanguage(lang) {
  const code = SITE_I18N[lang] ? lang : "en";
  activeLang = code;
  const dict = SITE_I18N[code];
  document.documentElement.lang = code === "pt" ? "pt-BR" : code;

  document.querySelectorAll("[data-i18n]").forEach((el) => {
    const key = el.getAttribute("data-i18n");
    if (dict[key]) el.textContent = dict[key];
  });

  applyReleaseMetadata(dict);

  document.querySelectorAll("[data-lang-btn]").forEach((btn) => {
    btn.classList.toggle("active", btn.getAttribute("data-lang-btn") === code);
  });

  ["cta-manual-link", "nav-manual-link", "com-manual-link", "footer-manual-link"].forEach((id) => {
    const el = document.getElementById(id);
    if (el) el.href = `./manual/?lang=${code}`;
  });
  const interopManualLink = document.getElementById("interop-manual-link");
  if (interopManualLink) interopManualLink.href = `./manual/index.html?lang=${code}#p32-legacy-interop`;
  const navSupportLink = document.getElementById("nav-support-link");
  if (navSupportLink) navSupportLink.href = `./support.html?lang=${code}`;
  const supportBackLink = document.getElementById("support-back-link");
  if (supportBackLink) supportBackLink.href = `./?lang=${code}`;
  const privacyBackLink = document.getElementById("privacy-back-link");
  if (privacyBackLink) privacyBackLink.href = `./?lang=${code}`;
  const termsBackLink = document.getElementById("terms-back-link");
  if (termsBackLink) termsBackLink.href = `./?lang=${code}`;
  const footerPrivacyLink = document.getElementById("footer-privacy-link");
  if (footerPrivacyLink) footerPrivacyLink.href = `./privacy.html?lang=${code}`;
  const footerTermsLink = document.getElementById("footer-terms-link");
  if (footerTermsLink) footerTermsLink.href = `./terms.html?lang=${code}`;
  const privTermsLink = document.getElementById("priv-terms-link");
  if (privTermsLink) privTermsLink.href = `./terms.html?lang=${code}`;
  const termsPrivacyLink = document.getElementById("terms-privacy-link");
  if (termsPrivacyLink) termsPrivacyLink.href = `./privacy.html?lang=${code}`;
  document.querySelectorAll("[data-home-hash]").forEach((el) => {
    const hash = el.getAttribute("data-home-hash") || "";
    el.href = `./?lang=${code}${hash}`;
  });
  const activePage = document.body ? document.body.dataset.page : "";
  if (activePage === "support" && dict.supPageTitle) {
    document.title = dict.supPageTitle;
  } else if (activePage === "privacy" && dict.privPageTitle) {
    document.title = dict.privPageTitle;
  } else if (activePage === "terms" && dict.termsPageTitle) {
    document.title = dict.termsPageTitle;
  }
  const brandLink = document.getElementById("brand-home-link");
  if (brandLink) brandLink.href = `./?lang=${code}`;

  updateShowcase(activeShotMode);
  try { localStorage.setItem("degmill_lang", code); } catch (_) {}
}

function escapeHtml(value) {
  return String(value || "")
    .replaceAll("&", "&amp;")
    .replaceAll("<", "&lt;")
    .replaceAll(">", "&gt;")
    .replaceAll('"', "&quot;")
    .replaceAll("'", "&#39;");
}

function buildSupportAction(url, label, previewNote) {
  if (url) {
    return `<div class="support-actions"><a class="btn primary sm" href="${escapeHtml(url)}" target="_blank" rel="noopener">${escapeHtml(label)}</a></div>`;
  }
  return `<div class="support-actions"><button type="button" class="btn primary sm support-preview-btn" aria-disabled="true">${escapeHtml(label)}</button><span class="support-note">${escapeHtml(previewNote)}</span></div>`;
}

function buildCryptoCardContent(address, networks, label, previewNote) {
  const safeNetworks = escapeHtml(networks);
  if (address) {
    return `
      <div class="crypto-address-box">
        <code class="crypto-address" id="crypto-wallet-address">${escapeHtml(address)}</code>
        <span class="crypto-networks">${safeNetworks}</span>
      </div>
      <div class="support-actions">
        <button type="button" class="btn primary sm support-copy-btn" data-copy-target="crypto-wallet-address">${escapeHtml(label)}</button>
        <span class="support-copy-status" role="status"></span>
      </div>`;
  }
  return `
    <p class="crypto-networks">${safeNetworks}</p>
    <div class="support-actions">
      <button type="button" class="btn primary sm support-preview-btn" aria-disabled="true">${escapeHtml(label)}</button>
      <span class="support-note">${escapeHtml(previewNote)}</span>
    </div>`;
}

const copyFeedbackTimers = new WeakMap();
let lastCopyAnnouncement = "";

function legacyCopyText(text) {
  const previousFocus = document.activeElement;
  const field = Object.assign(document.createElement("textarea"), { value: text });
  field.setAttribute("readonly", "");
  field.style.cssText = "position:fixed;inset-block-start:0;opacity:0";
  document.body.append(field);
  field.select();
  try {
    return document.execCommand("copy");
  } finally {
    field.remove();
    if (previousFocus && typeof previousFocus.focus === "function") {
      previousFocus.focus({ preventScroll: true });
    }
  }
}

function reportCopyResult(button, ok, dict) {
  const statusEl = button.nextElementSibling;
  if (!statusEl) return;
  clearTimeout(copyFeedbackTimers.get(button));
  button.removeAttribute("data-copied");
  button.removeAttribute("data-failed");
  let message = ok ? dict.supCryptoCopied : dict.supCryptoCopyFailed;
  if (message === lastCopyAnnouncement) message += "\u00A0";
  lastCopyAnnouncement = message;
  statusEl.textContent = "";
  void button.offsetWidth;
  button.setAttribute(ok ? "data-copied" : "data-failed", "");
  requestAnimationFrame(() => {
    statusEl.textContent = message;
  });
  copyFeedbackTimers.set(button, setTimeout(() => {
    button.removeAttribute("data-copied");
    button.removeAttribute("data-failed");
    statusEl.textContent = "";
  }, 2000));
}

async function copyAddressFromTarget(button, targetEl) {
  const text = (targetEl.innerText || targetEl.textContent || "").trim();
  const dict = SITE_I18N[activeLang] || SITE_I18N.en;
  if (!text) return;
  try {
    if (navigator.clipboard && typeof navigator.clipboard.writeText === "function") {
      await navigator.clipboard.writeText(text);
      reportCopyResult(button, true, dict);
      return;
    }
    throw new Error("Clipboard API unavailable");
  } catch (_) {
    try {
      const ok = legacyCopyText(text);
      reportCopyResult(button, ok, dict);
    } catch (__) {
      reportCopyResult(button, false, dict);
    }
  }
}

function initSupportSection() {
  if ((!document.body || document.body.dataset.page !== "support") && window.location.hash === "#support") {
    window.location.replace(`./support.html?lang=${encodeURIComponent(activeLang)}`);
    return;
  }

  const container = document.getElementById("support-cards");
  if (!container) return;

  const dict = SITE_I18N[activeLang] || SITE_I18N.en;
  const channels = [
    {
      kind: "link",
      title: dict.supSponsorsTitle,
      body: dict.supSponsorsBody,
      btn: dict.supSponsorsBtn,
      url: DEGMILL_SUPPORT_CONFIG.githubSponsorsUrl
    },
    {
      kind: "link",
      title: dict.supKofiTitle,
      body: dict.supKofiBody,
      btn: dict.supKofiBtn,
      url: DEGMILL_SUPPORT_CONFIG.kofiUrl
    },
    {
      kind: "link",
      title: dict.supPixTitle,
      body: dict.supPixBody,
      btn: dict.supPixBtn,
      url: DEGMILL_SUPPORT_CONFIG.pixUrl
    },
    {
      kind: "crypto",
      title: dict.supCryptoTitle,
      body: dict.supCryptoBody,
      btn: dict.supCryptoBtn,
      address: DEGMILL_SUPPORT_CONFIG.cryptoAddress,
      networks: DEGMILL_SUPPORT_CONFIG.cryptoNetworks
    }
  ];

  const cards = channels
    .filter((ch) => DEGMILL_SUPPORT_CONFIG.previewMode || Boolean(ch.url || ch.address))
    .map((ch) => {
      const actionHtml = ch.kind === "crypto"
        ? buildCryptoCardContent(ch.address, ch.networks, ch.btn, dict.supPreviewNote)
        : buildSupportAction(ch.url, ch.btn, dict.supPreviewNote);
      return `<article class="info-card support-card"><div><h2>${escapeHtml(ch.title)}</h2><p>${escapeHtml(ch.body)}</p></div>${actionHtml}</article>`;
    });

  container.innerHTML = cards.join("");
}

document.addEventListener("DOMContentLoaded", () => {
  const os = detectVisitorOs();
  if (os) {
    document.querySelectorAll(".dl-card[data-os]").forEach((card) => {
      card.classList.toggle("recommended", card.getAttribute("data-os") === os);
    });
  }

  const params = new URLSearchParams(window.location.search);
  let lang = params.get("lang");
  if (!lang) {
    try {
      lang = localStorage.getItem("degmill_lang") || localStorage.getItem("degmill_site_lang");
    } catch (_) {}
  }
  if (!lang) {
    lang = detectPreferredLanguage();
  }
  applyLanguage(lang);
  initSupportSection();
  hydrateLatestRelease();
  SHOT_ORDER.forEach((key) => {
    const pre = new Image();
    pre.src = SHOT_META[key].src;
  });
  startShowcaseAutoplay();

  document.querySelectorAll("[data-lang-btn]").forEach((btn) => {
    btn.addEventListener("click", () => {
      applyLanguage(btn.getAttribute("data-lang-btn"));
      initSupportSection();
    });
  });

  document.querySelectorAll("[data-shot]").forEach((btn) => {
    btn.addEventListener("click", () => {
      updateShowcase(btn.getAttribute("data-shot"), true);
      startShowcaseAutoplay();
    });
  });

  document.addEventListener("click", (event) => {
    const copyBtn = event.target && event.target.closest ? event.target.closest("[data-copy-target]") : null;
    if (!copyBtn) return;
    const targetId = copyBtn.getAttribute("data-copy-target");
    const targetEl = targetId ? document.getElementById(targetId) : null;
    if (targetEl) copyAddressFromTarget(copyBtn, targetEl);
  });

  const showcaseFrame = document.getElementById("showcase-frame");
  if (showcaseFrame) {
    showcaseFrame.addEventListener("mouseenter", stopShowcaseAutoplay);
    showcaseFrame.addEventListener("mouseleave", startShowcaseAutoplay);
    showcaseFrame.addEventListener("focusin", stopShowcaseAutoplay);
    showcaseFrame.addEventListener("focusout", startShowcaseAutoplay);
  }
});
