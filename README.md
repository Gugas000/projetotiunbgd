# ENE0211 - Compactador de Arquivos por Codificacao de Huffman

Projeto da disciplina ENE0211 (Teoria da Informacao) - Prof. Daniel Guerreiro e Silva.

## Integrantes
- Gustavo de Oliveira Teixeira - Matricula: 190029218
- Daniel Alexandro Contreira Junior - Matricula: 190026308

## Configuração

O projeto foi desenvolvido em C++ apenas com a biblioteca padrão (C++17) com o Visual Studio Code. Os códigos foram compilados via cmd com:

- g++ -std=c++17 -O2 -Wall -Wextra -Wpedantic src\huffman.cpp -o huffman.exe
- g++ -std=c++17 -O2 -Wall -Wextra -Wpedantic src\huffman.cpp -o gerador.exe

Execução:

Compactação:
- huffman.exe -c "arquivo"

Descompactação:
- huffman.exe -d "arquivo"

Gerador de arquivo:
- gerador.exe "matr_1" "matr_2" "arquivo"   

Os testes de paridade entre original e descompactado foram feitos com o comando cmd:

- fc /b "arquivo_original" "arquivo_descompactado"

A verificação de hash SHA256 foi realizada com o comando cmd:

- certutil -hashfile "arquivo" SHA256

Os arquivos de testes de bordas foram gerados com Python via cmd:

Arquivo vazio:
- type nul > tests\borda_vazio.bin

Arquivo de 1 byte (letra 'A')
- python -c "open('tests/borda_1byte.bin','wb').write(b'A')"

Arquivo repetido (letra 'X' 1.000.000 vezes)
- python -c "open('tests/borda_1m_igual.bin','wb').write(b'X' * 1000000)"

Arquivo 256000 Bytes de distribuição uniforme:
- python -c "open('tests/borda_256_uniforme.bin','wb').write(bytes(range(256)) * 1000)"