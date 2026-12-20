# MouseTrail Gamer 2.1

Aplicativo portátil para Windows 10/11 x64, baseado no [MouseTrail-Windows](https://github.com/changymon/MouseTrail-Windows) de Reggie Chang (licença MIT). Esta versão integra o renderizador original e o Modo Gamer no mesmo executável, sem um controlador separado, instalador ou script de inicialização.

## Funcionalidades

- Linha, cometa luminoso e partículas, com as opções originais de cor, espessura e duração.
- Arco-íris, cores predefinidas e seletor de cor personalizada.
- Janela de configurações em português e menu na bandeja do Windows.
- Inicialização opcional com o Windows, minimizada na bandeja.
- Lista editável de jogos bloqueados: selecione o executável, digite seu nome ou escolha um processo em execução.
- Pausa manual e retomada automática ao fechar todos os jogos bloqueados.
- Preferências salvas no perfil do Windows; sem administrador, rede ou serviços.

## Primeiro uso

1. Se você utiliza o MouseTrail original ou o controlador Modo Gamer v1, desative a inicialização automática deles e feche ambos. O novo aplicativo não precisa deles. Ele reconhece esses nomes de executável e deixa o próprio overlay desligado enquanto algum deles estiver em execução.
2. Salve `MouseTrail-Gamer.exe` em uma pasta permanente e execute-o.
3. Configure a aparência do efeito.
4. Revise os executáveis na lista de jogos e marque **Iniciar com o Windows (minimizado)** se quiser.
5. Fechar a janela de configurações apenas a esconde. Abra-a novamente pelo ícone na bandeja. Para encerrar o aplicativo inteiro, clique com o botão direito no ícone e escolha **Encerrar totalmente** (também disponível na janela de configurações).

O FFXIV não está bloqueado inicialmente. Se nenhum outro jogo bloqueado estiver aberto e o efeito não estiver pausado manualmente, o MouseTrail estará liberado.

### Lista inicial

| Jogo | Nomes sugeridos |
| --- | --- |
| Overwatch | Overwatch.exe |
| Marvel Rivals | Marvel.exe, Marvel-Win64-Shipping.exe, MarvelRivals_Launcher.exe |
| Fortnite | FortniteLauncher.exe, FortniteClient-Win64-Shipping.exe e variantes BE/EAC_EOS |
| Call of Duty | cod.exe |
| Valorant | VALORANT.exe, VALORANT-Win64-Shipping.exe |

Os nomes podem variar com atualizações, lojas e launchers. Confira o executável real na aba Detalhes do Gerenciador de Tarefas ou selecione o arquivo diretamente. Adicione outros jogos conforme desejar. Não é preciso iniciar os jogos para selecionar os arquivos.

**Teste recomendado:** adicione `notepad.exe` à lista, abra o Bloco de Notas e confirme que o status indica "Modo Gamer ativo" e "Overlay encerrado". Feche o Bloco de Notas e veja se o efeito retorna. Remova `notepad.exe` após testar. Se sua versão do Bloco de Notas usar outro nome de processo, adicione esse nome.

## Como o Modo Gamer funciona

O aplicativo consulta apenas os nomes dos processos via API Toolhelp do Windows aproximadamente a cada 500 ms. Quando a lista de bloqueio corresponde a um processo, ele remove a janela de overlay, cancela o temporizador de desenho e libera as superfícies GDI+. A leitura contínua do cursor é interrompida. O processo único do MouseTrail Gamer permanece na bandeja consultando apenas os nomes dos processos, para restabelecer o efeito quando todos os jogos bloqueados terminarem. Se não conseguir consultar os processos, o aplicativo mantém o overlay desligado.

Nenhum jogo é aberto, fechado ou modificado pelo aplicativo. Ele não usa hooks, drivers, injeção de DLL, leitura de memória de jogos, captura de tela nem entrada sintética. A função de inicialização registra apenas o caminho do próprio executável no HKCU Run do usuário, quando a opção é marcada. Para desativá-la, desmarque a opção antes de excluir ou mover o programa. Caso mova o executável, abra-o novamente e marque a opção para atualizar o caminho.

**Compatibilidade com anti-cheats não é garantida.** A detecção por nome não é instantânea e depende de nomes corretos. Para não manter o aplicativo em execução durante jogos competitivos sem aprovação oficial, clique em **Encerrar totalmente** antes de abri-los. A pausa afeta apenas o efeito visual. Se quiser que nenhum processo do MouseTrail Gamer esteja em execução, use **Encerrar totalmente** e reabra manualmente depois. Deixar FFXIV liberado é uma preferência de configuração, não uma autorização da desenvolvedora do jogo.

## Compilação e download pelo GitHub

Este projeto foi produzido para compilar com MSVC no GitHub Actions.

1. Envie todos os arquivos deste projeto, inclusive o diretório oculto `.github`, para a raiz do repositório, preservando a estrutura.
2. Abra a aba **Actions**. A compilação é disparada quando há commits no branch main/master, ou pode ser iniciada manualmente no workflow **Build MouseTrail Gamer**.
3. Após o workflow terminar com sucesso, abra a execução e baixe **MouseTrail-Gamer-Windows-x64** em **Artifacts**. O ZIP terá o único executável e os arquivos de documentação/licença.
4. Extraia o EXE e execute-o.

O workflow compila o programa usando MSVC, inclui o runtime C++ estaticamente, executa testes de regras e um teste de inicialização sem overlay, um teste de ciclo de vida Win32 sem jogos e uma auditoria de código/importações PE. Gera o hash SHA-256, a lista de importações e um relatório de auditoria. Não é necessário compilar em seu PC nem usar um BAT para iniciar o programa. O executável não é assinado digitalmente; distribua junto do código-fonte e confira a origem antes de executar.

### Alternativa local para desenvolvedores

Abra um Developer Command Prompt x64 do Visual Studio 2022 com Desktop development with C++ e Windows SDK, na raiz do projeto:

```cmd
rc /nologo /fo app.res app.rc
cl /nologo /EHsc /O2 /MT /std:c++17 /utf-8 /DUNICODE /D_UNICODE /DNOMINMAX main.cpp app.res /link /SUBSYSTEM:WINDOWS /MANIFEST:NO /OUT:MouseTrail-Gamer.exe gdiplus.lib user32.lib gdi32.lib shell32.lib advapi32.lib comdlg32.lib ole32.lib
```

O binário gerado é portátil. As regras de bloqueio podem também ser testadas com qualquer compilador C++17 usando `tests/test_policy.cpp`.

## Preferências e origem

- Efeitos: as preferências existentes do MouseTrail original são lidas como valores iniciais quando não existe configuração nova (apenas estilo, cor, espessura e duração).
- A versão Gamer salva suas próprias preferências em `HKEY_CURRENT_USER\Software\MouseTrailGamer`.
- Inicialização opcional: `HKEY_CURRENT_USER\Software\Microsoft\Windows\CurrentVersion\Run`, valor `MouseTrailGamer`.
- Fonte base e licença: [changymon/MouseTrail-Windows](https://github.com/changymon/MouseTrail-Windows), Copyright (c) 2026 Reggie Chang. Licença MIT preservada em LICENSE, também incorporada ao recurso do EXE.
- Modificações: política de jogos, controles de inicialização, interface e ciclo de vida do overlay integrados.

## Segurança e revisão de compatibilidade

Consulte [ANTI_CHEAT_COMPATIBILITY.md](ANTI_CHEAT_COMPATIBILITY.md) (inglês) para a descrição técnica, os limites da auditoria e a política de uso. O resultado do GitHub Actions é evidência de testes técnicos, **não certificação ou autorização de um anti-cheat**. A auditoria não tenta inspecionar, desativar, contornar ou testar o sistema anti-cheat.

O aplicativo continua sem assinatura digital. A interface e o comportamento real em um PC Windows ainda requerem teste manual sem executar jogos protegidos.
