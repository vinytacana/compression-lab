# Compression Lab

> Do paradigma guloso à compressão moderna: um laboratório educacional interativo para estudar a codificação de Huffman, técnicas clássicas de compressão e formatos de arquivos reais.

[![CI nativa C17](https://github.com/vinytacana/compression-lab/actions/workflows/native-ci.yml/badge.svg?branch=main)](https://github.com/vinytacana/compression-lab/actions/workflows/native-ci.yml)
[![Release](https://img.shields.io/github/v/release/vinytacana/compression-lab)](https://github.com/vinytacana/compression-lab/releases/latest)
[![Licença MIT](https://img.shields.io/badge/licen%C3%A7a-MIT-blue.svg)](LICENSE)

## Estado atual

**Versão estável:** [v1.0.0](https://github.com/vinytacana/compression-lab/releases/tag/v1.0.0). O codec Huffman nativo em C17, a interface de linha de comando para arquivos e o laboratório educacional de terminal estão implementados.

O sistema de compilação da biblioteca e da CLI, a suíte de testes CTest e o fluxo de integração contínua com GitHub Actions estão disponíveis. O núcleo inclui operações de fluxo de bits com limites explícitos, uma API para o contêiner HUF1 em memória e a codificação e decodificação Huffman em memória. O formato RHF1, a API HTTP, a interface web e os benchmarks avançados permanecem como propostas futuras.

| Área | Estado | Descrição |
|---|---|---|
| Estrutura do repositório (`README.md`, `CONTRIBUTING.md`, `.editorconfig`, `.gitignore`, modelo de PR) | **Implementada** | Convenções, fluxo de contribuição e exclusão de artefatos |
| Compilação nativa C17, CLI, CTest e CI | **Implementada** | API de versão e status, comandos `--help` e `--version`, GCC, Clang e sanitizadores |
| Fundamentos de Huffman | **Implementados** | [Histograma de bytes](core/include/compression_lab/histogram.h), [min-heap determinístico](core/include/compression_lab/min_heap.h), [construção da árvore](core/include/compression_lab/huffman_tree.h), [comprimentos dos códigos](core/include/compression_lab/huffman_lengths.h) e [códigos canônicos](core/include/compression_lab/canonical_codes.h) |
| Fluxo de bits e contêiner HUF1 | **Implementados** | Leitura e escrita MSB-first e [validação estrutural do contêiner](docs/format-huf1.md) antes da decodificação |
| Codificador, decodificador e CRC-32 | **Implementados** | Codec HUF1 em memória, com áreas de trabalho fornecidas pelo chamador |
| Rastreamento educacional e laboratório de terminal | **Implementados** | Eventos nativos com limites, demonstrações e menu |
| RHF1 | **Futuro** | Não implementado |
| Backend Python/FastAPI | **Futuro** | Não implementado |
| Interface educacional React/TypeScript/D3.js | **Futuro** | Não implementada |
| Benchmarks e inspeção de formatos reais | **Futuro** | Não implementados |

## MVP de terminal

A primeira versão estável oferece um laboratório educacional de compressão inteiramente pelo terminal. O codec Huffman nativo e os comandos `compress`, `decompress`, `inspect` e `verify` permitem trabalhar com arquivos reais. O laboratório inclui rastreamento limitado de eventos de execução, visualizações ASCII, demonstrações não interativas, a opção `--no-color` e um menu interativo.

### Início rápido

Em um ambiente Linux com os pré-requisitos de compilação instalados:

```bash
git clone --branch v1.0.0 https://github.com/vinytacana/compression-lab.git
cd compression-lab
cmake -S core -B build/release -DCMAKE_BUILD_TYPE=Release
cmake --build build/release
./build/release/compression-lab menu
```

Para acompanhar a execução do algoritmo passo a passo:

```bash
./build/release/compression-lab demo "ABRACADABRA" --step
```

A interface web, o backend, a implantação com Docker, os algoritmos adicionais, a inspeção de formatos de arquivos e os benchmarks avançados ficam fora do escopo da v1.0.0.

## Propósito educacional

O **Compression Lab** é um projeto acadêmico e de portfólio voltado ao estudo, à implementação e à avaliação transparente de algoritmos de compressão sem perdas. Em vez de tentar superar bibliotecas industriais consolidadas, o projeto permite observar diretamente as estruturas de dados, as decisões gulosas, a codificação em nível de bits e o custo dos metadados do contêiner, mantendo os modelos teóricos separados dos resultados reais dos arquivos.

O projeto conecta três dimensões complementares:

1. **Teoria:** propriedade da escolha gulosa, subestrutura ótima, códigos binários livres de prefixo, filas de prioridade com min-heap e entropia de Shannon.
2. **Implementação de sistemas:** núcleo nativo em C17 orientado a bytes, com empacotamento explícito de bits, cabeçalhos, somas de verificação de integridade e validação da restauração dos dados.
3. **Formatos reais e comparações:** como objetivo futuro, estudar a combinação da codificação entrópica com técnicas de dicionário ou de repetição em formatos como DEFLATE/ZIP, PNG e JPEG, além de comparações com codecs de referência.

O código-fonte, a documentação técnica interna, as mensagens de commit e os pull requests utilizam inglês. Este README e a interface educacional utilizam português brasileiro.

## Codificação de Huffman e o paradigma guloso

Criada por David A. Huffman em 1952, a codificação de Huffman é um exemplo clássico de **algoritmo guloso** que produz uma solução ótima para a codificação símbolo a símbolo com códigos livres de prefixo, dadas frequências positivas conhecidas $f_i$:

$$\min \sum_i f_i \, d_i$$

onde $d_i$ é a profundidade (comprimento do código em bits) do símbolo $i$ na árvore binária de codificação. Para um único símbolo, o codec adota a convenção especial de um código de um bit (`0`), embora a profundidade estrutural seja zero.

- **Escolha gulosa e subestrutura ótima:** a cada etapa, selecionar e unir os dois nós de menor peso por meio de um min-heap preserva a existência de uma árvore ótima livre de prefixo. A repetição dessa escolha local produz um comprimento ponderado de caminhos globalmente ótimo para o modelo de símbolos de ordem zero.
- **Decodificação livre de prefixo:** como cada símbolo ocupa uma folha, nenhum código é prefixo de outro, permitindo a decodificação sequencial, bit a bit, sem delimitadores.
- **Entropia de Shannon versus arquivos reais:** dadas as probabilidades $p_i = f_i / N$, a entropia de ordem zero é $H(X) = -\sum_i p_i \log_2(p_i)$ e o comprimento médio dos códigos é $L = \sum_i p_i d_i$. Para dois ou mais símbolos com probabilidade positiva, vale $H \le L < H + 1$ para os códigos brutos. Arquivos comprimidos completos também incluem cabeçalhos, tabelas de comprimentos e bits de preenchimento para alinhamento em bytes.
- **Árvore de construção versus códigos canônicos:** os padrões de bits dos códigos canônicos podem diferir dos caminhos obtidos diretamente na árvore gulosa, preservando os mesmos comprimentos ótimos e permitindo uma representação compacta no cabeçalho.

## Arquitetura

O MVP atual executa a biblioteca nativa diretamente pela CLI:

```text
Interface de terminal (CLI e menu educacional)
  └── Núcleo nativo C17
        ├── Histograma, min-heap e árvore de Huffman
        ├── Comprimentos e códigos canônicos
        ├── Codificador e decodificador
        ├── Fluxo de bits, HUF1 e CRC-32
        └── Eventos reais de execução para visualização
```

A arquitetura estendida abaixo permanece como uma proposta futura, não como parte da versão publicada:

```text
Interface React / TypeScript / Vite + D3.js (futura)
  └── API HTTP (eventos JSON e fluxos binários)
        └── Backend Python / FastAPI (futuro)
              └── Subprocessos explícitos (sem pipelines de shell, recursos limitados)
                    └── Núcleo e CLI C17 + adaptadores de codecs de referência
```

### Núcleo de compressão C17

- Biblioteca e CLI independentes, compiladas com CMake, com suporte a GCC e Clang, CTest e sanitizadores.
- Alfabeto de bytes (`0..255`), frequências `uint64_t` com verificação de estouro e desempate determinístico no min-heap.
- Separação entre a construção gulosa da árvore e a atribuição de códigos canônicos, com suporte a comprimentos de até 255 bits.
- Leitor e escritor explícitos de bits em ordem MSB-first, formato binário próprio `HUF1`, verificação de integridade CRC-32 e validação rigorosa na decodificação.
- Eventos determinísticos de execução utilizados na reprodução educacional. RLE, RHF1 híbrido e LZ77 educacional permanecem como propostas futuras.

### Integração futura com FastAPI

- Camada de orquestração Python/FastAPI com endpoints de estado, rastreamento, compressão, descompressão, inspeção e benchmarks.
- Validação de entradas não confiáveis, limites de upload e saída, tempos máximos de execução, arquivos temporários isolados e tratamento estruturado de erros ao utilizar a CLI nativa e ferramentas de referência.

### Visualização futura com React e D3.js

- Aplicação web voltada a computadores, com React, TypeScript, Vite e D3.js/SVG e interface educacional em português brasileiro.
- Reprodução interativa da árvore de Huffman e do min-heap, navegação entre etapas, reprodução e pausa, controle de velocidade e teclado, destaque de pseudocódigo, caminhos de codificação e decodificação, tabela canônica e métricas separadas de entropia e tamanho do contêiner.
- Módulos posteriores para sequências RLE, janela deslizante LZ77, gráficos e exportações de benchmarks reproduzíveis e inspeção educacional das etapas de ZIP/DEFLATE, PNG e JPEG.

## Compilação e testes do núcleo nativo

**Pré-requisitos:** ambiente Linux/POSIX com libc que disponibilize a extensão `fopencookie`, CMake (`>= 3.22`), compilador C17 (`GCC` ou `Clang`), uma ferramenta de compilação como GNU Make ou Ninja e Python 3 para os testes de referência do CTest. Python é uma dependência dos testes, não do executável. A compilação deve ocorrer fora do diretório de código-fonte; a configuração diretamente dentro de `core/` é rejeitada.

### Compilação Debug e Release

```bash
cmake -S core -B build/debug -DCMAKE_BUILD_TYPE=Debug
cmake --build build/debug
ctest --test-dir build/debug --output-on-failure
```

Para compilar em modo `Release`:

```bash
cmake -S core -B build/release -DCMAKE_BUILD_TYPE=Release
cmake --build build/release
ctest --test-dir build/release --output-on-failure
```

Para selecionar um compilador específico (`gcc` ou `clang`), utilize `CC` durante a configuração:

```bash
CC=clang cmake -S core -B build/clang-debug -DCMAKE_BUILD_TYPE=Debug
cmake --build build/clang-debug
ctest --test-dir build/clang-debug --output-on-failure
```

### Sanitizadores opcionais (ASan e UBSan)

Ative AddressSanitizer e UndefinedBehaviorSanitizer com `-DCOMPRESSION_LAB_ENABLE_SANITIZERS=ON`. As bibliotecas de execução dos sanitizadores do compilador devem estar instaladas no ambiente:

```bash
CC=clang cmake -S core -B build/clang-asan \
  -DCMAKE_BUILD_TYPE=Debug \
  -DCOMPRESSION_LAB_ENABLE_SANITIZERS=ON
cmake --build build/clang-asan
ASAN_OPTIONS=detect_leaks=1 UBSAN_OPTIONS=print_stacktrace=1:halt_on_error=1 \
  ctest --test-dir build/clang-asan --output-on-failure
```

### Interface de linha de comando para arquivos

A CLI aceita arquivos regulares em Linux/POSIX e não utiliza pipelines de shell internamente. Os caminhos podem conter espaços. A opção `--no-color` pode ser usada antes do comando. A saída é em texto simples.

```bash
./build/debug/compression-lab compress "entrada.txt" "saida.huf"
./build/debug/compression-lab inspect "saida.huf"
./build/debug/compression-lab verify "saida.huf"
./build/debug/compression-lab decompress "saida.huf" "restaurado.txt"
cmp "entrada.txt" "restaurado.txt"
./build/debug/compression-lab compress --help
```

A compressão lê até 10 MiB. A entrada HUF1 é limitada a 10 MiB mais 540 bytes, inclusive para contêineres produzidos externamente. A restauração é limitada a 64 MiB. A compressão usa uma cópia da entrada, uma área de trabalho para o payload e um buffer do contêiner, limitados aproximadamente a três vezes o tamanho da entrada mais 540 bytes. A descompressão e a verificação usam uma cópia do contêiner e buffers separados para a área de trabalho e a saída, totalizando até aproximadamente 138 MiB nos limites individuais, além de custos adicionais. Falhas de alocação retornam um erro de limite de recursos.

Os caminhos de saída existentes, inclusive links simbólicos e aliases, não são sobrescritos nas condições de uso suportadas. Utilize diretórios de entrada e destino estáveis e confiáveis, sem modificar os arquivos de entrada durante a leitura. A substituição hostil e concorrente de diretórios ancestrais está fora da garantia de publicação. Um diretório temporário privado é criado no diretório de destino. Os arquivos de saída são criados com permissões não mais amplas que `0600`. O arquivo temporário concluído é descarregado e fechado antes de ser publicado por um hard link atômico que não substitui destinos existentes. Em falhas tratadas, o programa tenta remover os arquivos temporários.

Essa abordagem garante visibilidade atômica quando o sistema de arquivos suporta hard links, mas não garante durabilidade em caso de falha abrupta. Uma falha de limpeza após a publicação pode deixar um destino completo ou um diretório temporário. Se a saída do terminal falhar após a publicação, o destino completo permanece e o comando retorna o código 5. Encerramentos abruptos podem deixar arquivos temporários.

O comando `inspect` verifica a estrutura do contêiner e exibe o CRC declarado e os códigos canônicos. Ele informa o cabeçalho fixo, a tabela de símbolos e o total de metadados separadamente. O comando `verify` decodifica e verifica o CRC sem criar um arquivo de saída. O CRC detecta corrupção acidental, mas não autentica dados.

| Código de saída | Significado |
|---|---|
| `0` | Sucesso |
| `2` | Uso incorreto do comando |
| `3` | Entrada malformada ou falha de integridade |
| `4` | Limite de recursos |
| `5` | Erro de entrada/saída ou erro interno |

A compressão pode aumentar o tamanho do arquivo. Para uma entrada vazia, a taxa de compressão não é definida.

A integração contínua em [.github/workflows/native-ci.yml](.github/workflows/native-ci.yml) compila e testa GCC e Clang nas configurações `Debug`, `Release` e com sanitizadores.

## Visão geral do roadmap

O sistema de compilação nativa, a CI, o histograma, o min-heap, a árvore de Huffman, os comprimentos dos códigos, os códigos canônicos, o fluxo de bits, o contêiner HUF1, o CRC-32 e a codificação e decodificação Huffman estão implementados. O escopo estendido está registrado como possibilidade de evolução, sem compromisso de implementação na v1.0.0:

1. **Núcleo e laboratório de Huffman (P0):** compilação CMake/CTest, CI nativa, fundamentos de Huffman, operações de bits, HUF1, CRC-32, codec, CLI de arquivos, rastreamento determinístico e reprodução pelo terminal (**implementados**). FastAPI, adaptadores e visualização React/D3.js permanecem adiados.
2. **Algoritmos adicionais e benchmarks (P1):** codec RLE e visualização, codec híbrido RHF1, LZ77 educacional com visualização da janela deslizante, execução de benchmarks reproduzíveis e painel com exportação CSV/JSON.
3. **Formatos reais e robustez (P2):** inspeção de blocos ZIP/DEFLATE, filtros PNG e IDAT, demonstrações das etapas do JPEG baseline e comparações de qualidade, comparação de codecs modernos (DEFLATE/zlib, Brotli, Zstandard, LZMA), integração ponta a ponta, robustez e documentação acadêmica.

## Contribuições

Consulte [CONTRIBUTING.md](CONTRIBUTING.md) para as convenções de branches, Conventional Commits, pull requests, verificações e atribuição de autoria.

## Laboratório educacional de terminal

A CLI Linux/POSIX inclui demonstrações em português brasileiro que utilizam a execução real do codec. Coloque a entrada entre aspas para preservar espaços. A entrada é interpretada como bytes; um caractere UTF-8 pode ocupar mais de um byte. O limite educacional é de 64 bytes e não altera os limites dos comandos de arquivo.

```bash
./build/release/compression-lab demo "ABRACADABRA"
./build/release/compression-lab demo "ABRACADABRA" --step
./build/release/compression-lab demo "ABRACADABRA" --tree
./build/release/compression-lab demo "ABRACADABRA" --decode
./build/release/compression-lab --no-color menu
```

Execute primeiro `cmake -S core -B build/release -DCMAKE_BUILD_TYPE=Release` e `cmake --build build/release`. Para instalar para o usuário atual:

```bash
install -Dm755 build/release/compression-lab "$HOME/.local/bin/compression-lab"
```

O renderizador utiliza Linux/POSIX e a extensão `fopencookie` da libc. No modo passo a passo, pressione Enter para avançar ou `q` para cancelar. Com entrada redirecionada, a apresentação é encerrada após 100 ms sem entrada disponível. Cada demonstração possui um orçamento de 200 eventos e limita a saída a 1.024 linhas. O menu oferece operações de arquivos e exemplos, incluindo entrada vazia, símbolo único e dados binários. Bytes de controle são escapados. A saída funciona em texto simples, sem cores ANSI.

A construção gulosa combina os dois menores pesos a cada fusão, com desempate determinístico. A árvore de construção estabelece os comprimentos dos códigos. Os códigos canônicos e sua árvore de decodificação podem atribuir caminhos de bits diferentes, mantendo os comprimentos.

### Exemplo: ABRACADABRA

```text
#8 (11)
|-- 0: A (5)
`-- 1: #7 (6)
    |-- 0: R (2)
    `-- 1: #6 (4)
        |-- 0: B (2)
        `-- 1: #5 (2)
            |-- 0: C (1)
            `-- 1: D (1)
```

Representação ilustrativa da árvore de construção. A demonstração do executável também apresenta a árvore de decodificação canônica, os códigos, os intervalos de bits e a restauração.

| Métrica | Resultado |
|---|---:|
| Entrada original | 11 bytes (88 bits) |
| Payload útil | 23 bits |
| Payload empacotado | 3 bytes (`69 CF 68`) |
| Preenchimento (padding) | 1 bit |
| Cabeçalho fixo | 28 bytes |
| Tabela de símbolos | 10 bytes |
| Metadados totais | 38 bytes |
| Contêiner HUF1 completo | 41 bytes |
| CRC-32 | `9AE96B5F` |
| Redução dos bits úteis | 73,86% |
| Aumento do tamanho do contêiner | 272,73% |

O número de bits úteis do payload exclui preenchimento e metadados. Embora Huffman represente os 88 bits originais em apenas 23 bits úteis, o arquivo HUF1 completo ocupa 41 bytes por causa do cabeçalho e da tabela de símbolos. Essa diferença demonstra por que reduzir os bits da mensagem não implica necessariamente reduzir o tamanho total do arquivo.

O CRC-32 detecta corrupção acidental e não autentica dados. Trata-se de uma implementação educacional, sem alegações de desempenho industrial. A interface web e os algoritmos adicionais permanecem como propostas futuras.

## Licença e autoria

Este projeto é distribuído sob a [licença MIT](LICENSE).

Desenvolvido por [vinytacana](https://github.com/vinytacana) e [leo01m](https://github.com/leo01m).

Consulte também o [histórico de mudanças](CHANGELOG.md), a [especificação do formato HUF1](docs/format-huf1.md) e as [notas da versão 1.0.0](docs/release-notes-v1.0.0.md).
