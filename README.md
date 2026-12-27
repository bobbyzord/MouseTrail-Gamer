# MouseTrail Gamer 2.3.0

Rastros de cursor para Windows 10/11 x64. [Baixar o EXE da última versão](https://github.com/bobbyzord/MouseTrail-Gamer/releases/latest/download/MouseTrail-Gamer.exe) · [Releases](https://github.com/bobbyzord/MouseTrail-Gamer/releases)

## Primeiro uso

1. Na versão anterior, escolha **Encerrar totalmente**. Substitua o executável na mesma pasta gravável do seu usuário e abra o novo arquivo. Não precisa de privilégios de administrador. Se mudar o caminho, reconfigure a inicialização com Windows.
2. Na aba **Efeitos**, passe o mouse sobre um cartão para ver a prévia e clique para escolher. Néon, Arcano, Chamas e Gelo carregam uma cor inicial própria. Use **Formato** para alternar entre desligado, anel, anel duplo e arcos. O destaque acompanha a ponta do cursor mesmo parado. Desligue **Rastro** para usar só o destaque. Clique nos valores para mudar raio, traço e opacidade. A prévia é ilustrativa e continua durante a pausa. Ajuste cor, duração e espessura. Para experimentar no desktop, marque **Usar também fora dos jogos** e desmarque depois.
3. Em **Jogos e ajustes**, a lista indica **onde ativar**. Inclui nomes sugeridos de WoW, WoW Classic, FFXIV, PoE 1 e 2, Diablo III, IV e II Resurrected. Use **Adicionar .exe** ou selecione um processo e clique em **Adicionar nome**. Selecione o cliente do jogo, não o launcher. Remova variantes que não utiliza. A comparação usa só o nome, sem diferenciar maiúsculas. Uma lista vazia é válida.
4. O efeito acompanha o aplicativo em foco. Ao alternar para outra janela, ele para por padrão. O modo opcional fora de jogos inclui aplicativos comuns e outros jogos, exceto nomes predefinidos de Overwatch, Marvel Rivals, Fortnite, CoD e Valorant. Adicionar explicitamente um deles tem prioridade. A lista de bloqueio personalizada da versão anterior não é importada como permissão. As preferências de aparência continuam em HKCU\\Software\\MouseTrailGamer.
5. Fechar a janela minimiza para a bandeja. Use **Encerrar totalmente** para sair. Em tela cheia exclusiva o rastro pode não aparecer. Prefira janela sem bordas.

## Atualizações

Ao iniciar, o app consulta em segundo plano a release estável mais recente de bobbyzord/MouseTrail-Gamer. Para desativar, desmarque **Atualizar automaticamente ao iniciar**. **Verificar agora** autoriza uma consulta e instalação mesmo com a opção desligada. Aguarde a indicação de atualização pronta e use **Encerrar totalmente**. O app troca o arquivo ao sair e a nova versão roda na abertura seguinte. Se sair antes de concluir a transferência, tente novamente. Uma cópia anterior fica ao lado do EXE com sufixo .bak. Para restaurar, encerre, renomeie o EXE atual e remova o sufixo da cópia. Desative a atualização automática para permanecer na versão antiga.

O download usa HTTPS, nome e URL fixos por versão e SHA-256 informado pela API do GitHub. Isso depende da segurança do repositório e não substitui uma assinatura digital independente. Não há telemetria nem envio dos nomes de programas. Consulte [os limites e a auditoria](ANTI_CHEAT_COMPATIBILITY.md). Sem aprovação de anti-cheats. Antes de jogos protegidos sem autorização, encerre totalmente o app.

## Desenvolvimento

O workflow Build MouseTrail Gamer compila com MSVC e executa testes de política, atualização offline e ciclo de vida Win32. Para publicar, informe a tag v2.3.0 e o ID da execução aprovada em Publish MouseTrail Gamer release. Para futuras versões, atualize também current em updater.h, os testes, os recursos e as legendas.

Baseado em [MouseTrail-Windows](https://github.com/changymon/MouseTrail-Windows), © 2026 Reggie Chang, MIT. Licença em LICENSE e nos recursos do EXE. Referências visuais dos novos efeitos originais: [CursorTrail](https://www.curseforge.com/wow/addons/cursortrail) e [SparkleTrail](https://www.curseforge.com/wow/addons/sparkletrail).
