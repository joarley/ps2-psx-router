# ps2-psx-router

Um ELF pequeno para PlayStation 2 que detecta se está rodando num **PS2 comum** ou num
**Sony PSX (DESR)** e abre um programa diferente para cada console.

Feito para um único cartão SD num dispositivo MMCE (sd2psx / sd2psXtd, MemCard PRO 2…)
usado num PS2 e num PSX, com boot pelo [PS2BBL](https://github.com/israpps/PlayStation2-Basic-BootLoader).
O PS2BBL lê o mesmo menu do SD nos dois consoles; o router faz cada botão abrir o app
específico de cada console, com configurações próprias, sem um atrapalhar o outro.
Nada precisa ficar gravado dentro do cartão de memória de boot.

[English](README.md)

> **Situação:** compila sem erros; **ainda não testado no console**. Relatos são bem-vindos.

## Como funciona

1. O PS2BBL abre `router/auto.elf`.
2. O router reinicia o IOP e carrega SIO2MAN, iomanX, fileXio e
   [MMCEMAN](https://github.com/ps2-mmce/mmceman) para ler o SD (`mmce0:/`, `mmce1:/`).
3. Verifica `rom0:PSXVER`, arquivo que só existe na ROM do PSX.
4. Lê um INI com **o mesmo nome do ELF** (`auto.elf` → `auto.ini`, na mesma pasta).
5. Abre a primeira entrada `PS2 =` ou `PSX =` que existir. Se nenhuma funcionar, tenta as
   `FALLBACK =`; se nada abrir, mostra o erro e volta ao menu do console.

O programa aberto recebe o próprio caminho em `argv[0]`, então NHDDL, wOPL etc. continuam
achando a configuração ao lado do ELF.

Como o nome do INI segue o nome do ELF, copie o mesmo binário uma vez por botão:

```
mmce0:/apps/router/auto.elf  + auto.ini    -> NHDDL de cada console
mmce0:/apps/router/wopl.elf  + wopl.ini    -> wOPL de cada console
```

## Formato do INI

```ini
PS2 = mmce?:/apps/NHDDL-PS2/nhddl.elf
PSX = mmce?:/apps/NHDDL-PSX/nhddl.elf
FALLBACK = mmce?:/apps/wLaunchELF/wLaunchELF.ELF
; VERBOSE = 1       ; mostra console detectado e caminho (pausa de 2 s)
; ERROR_DELAY = 5   ; segundos que o erro fica na tela
```

| Chave | Significado |
|---|---|
| `PS2` | ELF no PS2 comum. Pode repetir; tenta em ordem (até 8). |
| `PSX` | ELF no PSX (DESR). Pode repetir; tenta em ordem. |
| `FALLBACK` | Tentado quando todas as entradas do console falharam. |
| `VERBOSE` | `1` mostra o que está acontecendo. Padrão `0` (silencioso, só mostra erros). |
| `ERROR_DELAY` | Segundos com o erro na tela. Padrão `5`. |

Caminhos: `mmce0:/`, `mmce1:/`, `mc0:/`, `mc1:/`, e `mmce?:/` / `mc?:/`, que tentam primeiro o
slot de onde o router foi aberto. Comentários começam com `;` ou `#`.

## Exemplo de menu PS2BBL único

Veja [examples/](examples). As entradas iguais nos dois consoles (wLaunchELF, disco…) apontam
direto para o app; só as específicas passam pelo router.

Requisito: o PS2BBL do cartão de boot precisa ter suporte a MMCE (abrir caminhos `mmce?:/`),
tanto no PS2 quanto no PSX.

## Compilar

Usa o contêiner oficial [ps2dev](https://hub.docker.com/r/ps2dev/ps2dev); o `make` baixa o
`mmceman.irx` das releases de [ps2-mmce/mmceman](https://github.com/ps2-mmce/mmceman).

```powershell
.\build.ps1      # Windows, WSL containers (wslc)
```
```sh
./build.sh       # Linux/macOS com docker ou podman
```

Saída: `build/router.elf`.

## Licença

MIT, veja [LICENSE](LICENSE).
