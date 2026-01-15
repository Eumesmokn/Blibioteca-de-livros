/*
  Sistema de Gerenciamento de Biblioteca
  linguagem C (arquivo único: biblioteca.c)

  Implementa:
   - Structs: Livro, Usuario, Emprestimo
   - Vetores para armazenar dados em memória
   - Carregamento/salvamento em arquivos txt
   - Backup automático (gera arquivos *_backup_timestamp.txt)
   - Menus e submenus
   - Funções solicitadas: cadastrar, pesquisar, emprestar, devolver, renovar, relatórios, etc.

  Observe:
   - Arquivos usados: livros.txt, usuarios.txt, emprestimos.txt
   - Formato simples: registros em linhas, campos separados por '|'
*/

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define MAX_LIVROS 1000
#define MAX_USUARIOS 500
#define MAX_EMPRESTIMOS 2000

#define ARQ_LIVROS "livros.txt"
#define ARQ_USUARIOS "usuarios.txt"
#define ARQ_EMPRESTIMOS "emprestimos.txt"

/* --- Tipos e Structs --- */

typedef struct {
    int dia, mes, ano;
} Data;

typedef struct {
    int codigo;                      // codigo do livro
    char titulo[101];                // até 100 chars
    char autor[81];                  // até 80 chars
    char editora[61];                // até 60 chars
    int ano_publicacao;
    int exemplares_disponiveis;      // número de exemplares disponíveis
    int total_exemplares;            // total existentes (útil para devolução/relatório)
    int contadorEmprestimos;         // quantas vezes já foi emprestado (relatório)
} Livro;

typedef struct {
    int matricula;                   // matrícula do usuário
    char nome[101];
    char curso[51];
    char telefone[16];
    Data data_cadastro;
} Usuario;

typedef enum {ATIVO=0, DEVOLVIDO=1} StatusEmprestimo;

typedef struct {
    int codigoEmprestimo;
    int matriculaUsuario;
    int codigoLivro;
    Data dataEmprestimo;
    Data dataPrevistaDevolucao; // 7 dias depois
    StatusEmprestimo status;    // ativo / devolvido
    int renovacoes;             // número de renovações feitas
} Emprestimo;

/* --- Dados em memória --- */

Livro livros[MAX_LIVROS];
int nLivros = 0;

Usuario usuarios[MAX_USUARIOS];
int nUsuarios = 0;

Emprestimo emprestimos[MAX_EMPRESTIMOS];
int nEmprestimos = 0;

/* --- Funções utilitárias de data --- */

int dataToDays(Data d) {
    // Converte data aproximada para número de dias desde uma referência simples
    // (cálculo simplificado: assume anos de 365 dias, meses de 30 dias) — suficiente para comparação básica
    return d.ano * 365 + d.mes * 30 + d.dia;
}

int compararDatas(Data a, Data b) {
    int da = dataToDays(a);
    int db = dataToDays(b);
    if (da < db) return -1;
    if (da > db) return 1;
    return 0;
}

Data today() {
    time_t t = time(NULL);
    struct tm *tm = localtime(&t);
    Data d;
    d.dia = tm->tm_mday;
    d.mes  = tm->tm_mon + 1;
    d.ano  = tm->tm_year + 1900;
    return d;
}

Data adicionarDias(Data d, int dias) {
    // Função robusta que adiciona dias levando em conta meses e anos (manutenção simples)
    // Vamos converter para time_t via struct tm para precisão.
    struct tm tm = {0};
    tm.tm_mday = d.dia;
    tm.tm_mon  = d.mes - 1;
    tm.tm_year = d.ano - 1900;
    tm.tm_hour = 12; // evitar problemas com horário de verão

    time_t t = mktime(&tm);
    if (t == -1) return d;
    t += (time_t) dias * 24 * 3600;
    struct tm *res = localtime(&t);
    Data r;
    r.dia = res->tm_mday;
    r.mes = res->tm_mon + 1;
    r.ano = res->tm_year + 1900;
    return r;
}

void imprimirData(Data d) {
    printf("%02d/%02d/%04d", d.dia, d.mes, d.ano);
}

/* --- Funções de I/O com strings --- */

void limparBuffer() {
    int c;
    while ((c = getchar()) != '\n' && c != EOF) {}
}

void lerLinha(char *dest, int tamanho) {
    if (fgets(dest, tamanho, stdin) == NULL) {
        dest[0] = '\0';
        return;
    }
    // remover newline
    size_t len = strlen(dest);
    if (len > 0 && (dest[len-1] == '\n' || dest[len-1] == '\r')) dest[len-1] = '\0';
    // remover \r se presente
    len = strlen(dest);
    if (len > 0 && dest[len-1] == '\r') dest[len-1] = '\0';
}

/* --- Inicialização e arquivos --- */

void criarBackup(const char *origem) {
    // gera nome backup com timestamp
    time_t t = time(NULL);
    struct tm *tm = localtime(&t);
    char nome[256];
    snprintf(nome, sizeof(nome), "%s_backup_%04d%02d%02d_%02d%02d%02d.txt",
             origem,
             tm->tm_year+1900, tm->tm_mon+1, tm->tm_mday,
             tm->tm_hour, tm->tm_min, tm->tm_sec);

    FILE *fOrig = fopen(origem, "r");
    if (!fOrig) return; // nada a copiar
    FILE *fBak = fopen(nome, "w");
    if (!fBak) { fclose(fOrig); return; }

    char linha[1024];
    while (fgets(linha, sizeof(linha), fOrig)) {
        fputs(linha, fBak);
    }
    fclose(fOrig);
    fclose(fBak);
}

void salvarLivros() {
    criarBackup(ARQ_LIVROS);
    FILE *f = fopen(ARQ_LIVROS, "w");
    if (!f) { printf("Erro ao abrir %s para escrita.\n", ARQ_LIVROS); return; }
    for (int i=0;i<nLivros;i++) {
        Livro *L = &livros[i];
        // campos: codigo|titulo|autor|editora|ano|exemplares_disponiveis|total_exemplares|contadorEmprestimos
        fprintf(f, "%d|%s|%s|%s|%d|%d|%d|%d\n",
                L->codigo, L->titulo, L->autor, L->editora, L->ano_publicacao,
                L->exemplares_disponiveis, L->total_exemplares, L->contadorEmprestimos);
    }
    fclose(f);
}

void salvarUsuarios() {
    criarBackup(ARQ_USUARIOS);
    FILE *f = fopen(ARQ_USUARIOS, "w");
    if (!f) { printf("Erro ao abrir %s para escrita.\n", ARQ_USUARIOS); return; }
    for (int i=0;i<nUsuarios;i++) {
        Usuario *U = &usuarios[i];
        // matricula|nome|curso|telefone|dia|mes|ano
        fprintf(f, "%d|%s|%s|%s|%d|%d|%d\n",
                U->matricula, U->nome, U->curso, U->telefone,
                U->data_cadastro.dia, U->data_cadastro.mes, U->data_cadastro.ano);
    }
    fclose(f);
}

void salvarEmprestimos() {
    criarBackup(ARQ_EMPRESTIMOS);
    FILE *f = fopen(ARQ_EMPRESTIMOS, "w");
    if (!f) { printf("Erro ao abrir %s para escrita.\n", ARQ_EMPRESTIMOS); return; }
    for (int i=0;i<nEmprestimos;i++) {
        Emprestimo *E = &emprestimos[i];
        // codigoEmprestimo|matricula|codigoLivro|diaE|mesE|anoE|diaPrev|mesPrev|anoPrev|status|renovacoes
        fprintf(f, "%d|%d|%d|%d|%d|%d|%d|%d|%d|%d|%d\n",
                E->codigoEmprestimo, E->matriculaUsuario, E->codigoLivro,
                E->dataEmprestimo.dia, E->dataEmprestimo.mes, E->dataEmprestimo.ano,
                E->dataPrevistaDevolucao.dia, E->dataPrevistaDevolucao.mes, E->dataPrevistaDevolucao.ano,
                (int)E->status, E->renovacoes);
    }
    fclose(f);
}

void carregarLivros() {
    FILE *f = fopen(ARQ_LIVROS, "r");
    if (!f) { /* sem arquivo ainda */ nLivros = 0; return; }
    char linha[1024];
    nLivros = 0;
    while (fgets(linha, sizeof(linha), f)) {
        if (nLivros >= MAX_LIVROS) break;
        // remover newline
        char *p = linha;
        char *tok;
        Livro L;
        tok = strtok(p, "|"); if(!tok) continue; L.codigo = atoi(tok);
        tok = strtok(NULL, "|"); if(!tok) continue; strncpy(L.titulo, tok, 100); L.titulo[100]=0;
        tok = strtok(NULL, "|"); if(!tok) continue; strncpy(L.autor, tok, 80); L.autor[80]=0;
        tok = strtok(NULL, "|"); if(!tok) continue; strncpy(L.editora, tok, 60); L.editora[60]=0;
        tok = strtok(NULL, "|"); if(!tok) continue; L.ano_publicacao = atoi(tok);
        tok = strtok(NULL, "|"); if(!tok) continue; L.exemplares_disponiveis = atoi(tok);
        tok = strtok(NULL, "|"); if(!tok) continue; L.total_exemplares = atoi(tok);
        tok = strtok(NULL, "|"); if(!tok) continue; L.contadorEmprestimos = atoi(tok);
        livros[nLivros++] = L;
    }
    fclose(f);
}

void carregarUsuarios() {
    FILE *f = fopen(ARQ_USUARIOS, "r");
    if (!f) { nUsuarios = 0; return; }
    char linha[512];
    nUsuarios = 0;
    while (fgets(linha, sizeof(linha), f)) {
        if (nUsuarios >= MAX_USUARIOS) break;
        char *p = linha;
        char *tok;
        Usuario U;
        tok = strtok(p, "|"); if(!tok) continue; U.matricula = atoi(tok);
        tok = strtok(NULL, "|"); if(!tok) continue; strncpy(U.nome, tok, 100); U.nome[100]=0;
        tok = strtok(NULL, "|"); if(!tok) continue; strncpy(U.curso, tok, 50); U.curso[50]=0;
        tok = strtok(NULL, "|"); if(!tok) continue; strncpy(U.telefone, tok, 15); U.telefone[15]=0;
        tok = strtok(NULL, "|"); if(!tok) continue; U.data_cadastro.dia = atoi(tok);
        tok = strtok(NULL, "|"); if(!tok) continue; U.data_cadastro.mes = atoi(tok);
        tok = strtok(NULL, "|"); if(!tok) continue; U.data_cadastro.ano = atoi(tok);
        usuarios[nUsuarios++] = U;
    }
    fclose(f);
}

void carregarEmprestimos() {
    FILE *f = fopen(ARQ_EMPRESTIMOS, "r");
    if (!f) { nEmprestimos = 0; return; }
    char linha[512];
    nEmprestimos = 0;
    while (fgets(linha, sizeof(linha), f)) {
        if (nEmprestimos >= MAX_EMPRESTIMOS) break;
        char *p = linha;
        char *tok;
        Emprestimo E;
        tok = strtok(p, "|"); if(!tok) continue; E.codigoEmprestimo = atoi(tok);
        tok = strtok(NULL, "|"); if(!tok) continue; E.matriculaUsuario = atoi(tok);
        tok = strtok(NULL, "|"); if(!tok) continue; E.codigoLivro = atoi(tok);
        tok = strtok(NULL, "|"); if(!tok) continue; E.dataEmprestimo.dia = atoi(tok);
        tok = strtok(NULL, "|"); if(!tok) continue; E.dataEmprestimo.mes = atoi(tok);
        tok = strtok(NULL, "|"); if(!tok) continue; E.dataEmprestimo.ano = atoi(tok);
        tok = strtok(NULL, "|"); if(!tok) continue; E.dataPrevistaDevolucao.dia = atoi(tok);
        tok = strtok(NULL, "|"); if(!tok) continue; E.dataPrevistaDevolucao.mes = atoi(tok);
        tok = strtok(NULL, "|"); if(!tok) continue; E.dataPrevistaDevolucao.ano = atoi(tok);
        tok = strtok(NULL, "|"); if(!tok) continue; E.status = (StatusEmprestimo)atoi(tok);
        tok = strtok(NULL, "|"); if(!tok) continue; E.renovacoes = atoi(tok);
        emprestimos[nEmprestimos++] = E;
    }
    fclose(f);
}

void carregarDados() {
    carregarLivros();
    carregarUsuarios();
    carregarEmprestimos();
}

/* --- Funções de busca --- */

int buscarIndiceLivroPorCodigo(int codigo) {
    for (int i=0;i<nLivros;i++) if (livros[i].codigo == codigo) return i;
    return -1;
}

int buscarIndiceUsuarioPorMatricula(int matricula) {
    for (int i=0;i<nUsuarios;i++) if (usuarios[i].matricula == matricula) return i;
    return -1;
}

int buscarEmprestimoAtivoPorCodigoEmprestimo(int codEmp) {
    for (int i=0;i<nEmprestimos;i++) if (emprestimos[i].codigoEmprestimo == codEmp && emprestimos[i].status==ATIVO) return i;
    return -1;
}

/* Pesquisa por título (retorna primeira ocorrência) */
int pesquisarLivroPorTitulo(const char *titulo) {
    for (int i=0;i<nLivros;i++) {
        if (strcasestr(livros[i].titulo, titulo) != NULL) return i;
    }
    return -1;
}

/* Pesquisa por autor (retorna primeira ocorrência) */
int pesquisarLivroPorAutor(const char *autor) {
    for (int i=0;i<nLivros;i++) {
        if (strcasestr(livros[i].autor, autor) != NULL) return i;
    }
    return -1;
}

/* Pesquisa de usuário por nome (retorna primeira ocorrência) */
int pesquisarUsuarioPorNome(const char *nome) {
    for (int i=0;i<nUsuarios;i++) {
        if (strcasestr(usuarios[i].nome, nome) != NULL) return i;
    }
    return -1;
}

/* --- Operações principais (cadastros, empréstimos, devoluções) --- */

void cadastrarLivro() {
    if (nLivros >= MAX_LIVROS) { printf("Capacidade de livros cheia.\n"); return; }

    Livro L;
    printf("Cadastrar novo livro\n");
    printf("Código (inteiro): ");
    if (scanf("%d", &L.codigo) != 1) { limparBuffer(); printf("Entrada inválida.\n"); return; }
    limparBuffer();
    if (buscarIndiceLivroPorCodigo(L.codigo) != -1) { printf("Livro com código %d já existe.\n", L.codigo); return; }

    printf("Título: ");
    lerLinha(L.titulo, sizeof(L.titulo));
    printf("Autor: ");
    lerLinha(L.autor, sizeof(L.autor));
    printf("Editora: ");
    lerLinha(L.editora, sizeof(L.editora));
    printf("Ano de publicação: ");
    if (scanf("%d", &L.ano_publicacao) != 1) { limparBuffer(); printf("Entrada inválida.\n"); return; }
    printf("Número de exemplares (total): ");
    if (scanf("%d", &L.total_exemplares) != 1) { limparBuffer(); printf("Entrada inválida.\n"); return; }
    limparBuffer();
    if (L.total_exemplares < 0) L.total_exemplares = 0;
    L.exemplares_disponiveis = L.total_exemplares;
    L.contadorEmprestimos = 0;

    livros[nLivros++] = L;
    salvarLivros();
    printf("Livro cadastrado com sucesso.\n");
}

void cadastrarUsuario() {
    if (nUsuarios >= MAX_USUARIOS) { printf("Capacidade de usuários cheia.\n"); return; }

    Usuario U;
    printf("Cadastrar novo usuário\n");
    printf("Matrícula (inteiro): ");
    if (scanf("%d", &U.matricula) != 1) { limparBuffer(); printf("Entrada inválida.\n"); return; }
    limparBuffer();
    if (buscarIndiceUsuarioPorMatricula(U.matricula) != -1) { printf("Usuário com matrícula %d já existe.\n", U.matricula); return; }

    printf("Nome completo: ");
    lerLinha(U.nome, sizeof(U.nome));
    printf("Curso: ");
    lerLinha(U.curso, sizeof(U.curso));
    printf("Telefone: ");
    lerLinha(U.telefone, sizeof(U.telefone));

    Data d = today();
    U.data_cadastro = d;

    usuarios[nUsuarios++] = U;
    salvarUsuarios();
    printf("Usuário cadastrado com sucesso (data cadastro: ");
    imprimirData(U.data_cadastro);
    printf(").\n");
}

void listarLivros() {
    printf("\n--- LISTA DE LIVROS (%d) ---\n", nLivros);
    for (int i=0;i<nLivros;i++) {
        Livro *L = &livros[i];
        printf("Código: %d | Título: %s | Autor: %s | Editora: %s | Ano: %d | Disponíveis: %d/%d | Emprestado vezes: %d\n",
               L->codigo, L->titulo, L->autor, L->editora, L->ano_publicacao, L->exemplares_disponiveis, L->total_exemplares, L->contadorEmprestimos);
    }
}

void listarUsuarios() {
    printf("\n--- LISTA DE USUÁRIOS (%d) ---\n", nUsuarios);
    for (int i=0;i<nUsuarios;i++) {
        Usuario *U = &usuarios[i];
        printf("Matrícula: %d | Nome: %s | Curso: %s | Telefone: %s | Cadastro: ", U->matricula, U->nome, U->curso, U->telefone);
        imprimirData(U->data_cadastro);
        printf("\n");
    }
}

int gerarCodigoEmprestimo() {
    int max = 0;
    for (int i=0;i<nEmprestimos;i++) if (emprestimos[i].codigoEmprestimo > max) max = emprestimos[i].codigoEmprestimo;
    return max + 1;
}

void realizarEmprestimo() {
    if (nEmprestimos >= MAX_EMPRESTIMOS) { printf("Capacidade de empréstimos cheia.\n"); return; }
    int matricula, codigoLivro;
    printf("Realizar empréstimo\n");
    printf("Matrícula do usuário: ");
    if (scanf("%d", &matricula) != 1) { limparBuffer(); printf("Entrada inválida.\n"); return; }
    int idxU = buscarIndiceUsuarioPorMatricula(matricula);
    if (idxU == -1) { printf("Usuário não encontrado.\n"); limparBuffer(); return; }

    printf("Código do livro: ");
    if (scanf("%d", &codigoLivro) != 1) { limparBuffer(); printf("Entrada inválida.\n"); return; }
    int idxL = buscarIndiceLivroPorCodigo(codigoLivro);
    if (idxL == -1) { printf("Livro não encontrado.\n"); limparBuffer(); return; }

    Livro *L = &livros[idxL];
    if (L->exemplares_disponiveis <= 0) { printf("Não há exemplares disponíveis para este livro.\n"); limparBuffer(); return; }

    // Criar empréstimo
    Emprestimo E;
    E.codigoEmprestimo = gerarCodigoEmprestimo();
    E.matriculaUsuario = matricula;
    E.codigoLivro = codigoLivro;
    E.dataEmprestimo = today();
    E.dataPrevistaDevolucao = adicionarDias(E.dataEmprestimo, 7);
    E.status = ATIVO;
    E.renovacoes = 0;

    emprestimos[nEmprestimos++] = E;
    // atualizar livro
    L->exemplares_disponiveis -= 1;
    L->contadorEmprestimos += 1;

    salvarEmprestimos();
    salvarLivros();

    printf("Empréstimo cadastrado. Código do empréstimo: %d. Devolução prevista: ", E.codigoEmprestimo);
    imprimirData(E.dataPrevistaDevolucao);
    printf("\n");
    limparBuffer();
}

void realizarDevolucao() {
    int codEmp;
    printf("Devolução de empréstimo\n");
    printf("Código do empréstimo: ");
    if (scanf("%d", &codEmp) != 1) { limparBuffer(); printf("Entrada inválida.\n"); return; }
    int idx = -1;
    for (int i=0;i<nEmprestimos;i++) if (emprestimos[i].codigoEmprestimo == codEmp) { idx = i; break; }
    if (idx == -1) { printf("Empréstimo não encontrado.\n"); limparBuffer(); return; }
    Emprestimo *E = &emprestimos[idx];
    if (E->status == DEVOLVIDO) { printf("Este empréstimo já foi devolvido.\n"); limparBuffer(); return; }

    // marcar devolvido e atualizar livro
    E->status = DEVOLVIDO;
    int idxL = buscarIndiceLivroPorCodigo(E->codigoLivro);
    if (idxL != -1) {
        livros[idxL].exemplares_disponiveis += 1;
        if (livros[idxL].exemplares_disponiveis > livros[idxL].total_exemplares) livros[idxL].exemplares_disponiveis = livros[idxL].total_exemplares;
    }

    salvarEmprestimos();
    salvarLivros();
    printf("Devolução registrada com sucesso.\n");
    limparBuffer();
}

void listarEmprestimosAtivos() {
    printf("\n--- EMPRÉSTIMOS ATIVOS ---\n");
    int cont = 0;
    for (int i=0;i<nEmprestimos;i++) {
        Emprestimo *E = &emprestimos[i];
        if (E->status == ATIVO) {
            cont++;
            printf("Código Emp: %d | Usuário: %d | Livro: %d | Empréstimo: ", E->codigoEmprestimo, E->matriculaUsuario, E->codigoLivro);
            imprimirData(E->dataEmprestimo);
            printf(" | Prev. Devolução: "); imprimirData(E->dataPrevistaDevolucao);
            printf(" | Renov.: %d\n", E->renovacoes);
        }
    }
    if (cont == 0) printf("Nenhum empréstimo ativo.\n");
}

/* --- Pesquisa avançada --- */

void pesquisarLivrosMenu() {
    int opc;
    limparBuffer();
    printf("\nPesquisar livros\n");
    printf("1 - Por código\n2 - Por título (parte)\n3 - Por autor (parte)\n4 - Listar todos\nEscolha: ");
    if (scanf("%d", &opc) != 1) { limparBuffer(); printf("Entrada inválida.\n"); return; }
    limparBuffer();
    if (opc == 1) {
        int codigo;
        printf("Código do livro: ");
        if (scanf("%d", &codigo) != 1) { limparBuffer(); printf("Entrada inválida.\n"); return; }
        int idx = buscarIndiceLivroPorCodigo(codigo);
        if (idx == -1) printf("Livro não encontrado.\n");
        else {
            Livro *L = &livros[idx];
            printf("Código: %d | Título: %s | Autor: %s | Editora: %s | Ano: %d | Disponíveis: %d/%d | Emprestado vezes: %d\n",
                   L->codigo, L->titulo, L->autor, L->editora, L->ano_publicacao, L->exemplares_disponiveis, L->total_exemplares, L->contadorEmprestimos);
        }
    } else if (opc == 2) {
        char termo[101];
        printf("Digite parte do título: ");
        lerLinha(termo, sizeof(termo));
        int found = 0;
        for (int i=0;i<nLivros;i++) {
            if (strcasestr(livros[i].titulo, termo) != NULL) {
                Livro *L = &livros[i];
                printf("Código: %d | Título: %s | Autor: %s | Disponíveis: %d/%d\n", L->codigo, L->titulo, L->autor, L->exemplares_disponiveis, L->total_exemplares);
                found++;
            }
        }
        if (!found) printf("Nenhum livro com esse título encontrado.\n");
    } else if (opc == 3) {
        char termo[81];
        printf("Digite parte do autor: ");
        lerLinha(termo, sizeof(termo));
        int found = 0;
        for (int i=0;i<nLivros;i++) {
            if (strcasestr(livros[i].autor, termo) != NULL) {
                Livro *L = &livros[i];
                printf("Código: %d | Título: %s | Autor: %s | Disponíveis: %d/%d\n", L->codigo, L->titulo, L->autor, L->exemplares_disponiveis, L->total_exemplares);
                found++;
            }
        }
        if (!found) printf("Nenhum livro desse autor encontrado.\n");
    } else if (opc == 4) {
        listarLivros();
    } else {
        printf("Opção inválida.\n");
    }
}

/* Pesquisa usuário */
void pesquisarUsuariosMenu() {
    int opc;
    limparBuffer();
    printf("\nPesquisar usuários\n");
    printf("1 - Por matrícula\n2 - Por nome (parte)\nEscolha: ");
    if (scanf("%d", &opc) != 1) { limparBuffer(); printf("Entrada inválida.\n"); return; }
    limparBuffer();
    if (opc == 1) {
        int mat;
        printf("Digite matrícula: ");
        if (scanf("%d", &mat) != 1) { limparBuffer(); printf("Entrada inválida.\n"); return; }
        int idx = buscarIndiceUsuarioPorMatricula(mat);
        if (idx == -1) printf("Usuário não encontrado.\n");
        else {
            Usuario *U = &usuarios[idx];
            printf("Matrícula: %d | Nome: %s | Curso: %s | Telefone: %s | Cadastro: ", U->matricula, U->nome, U->curso, U->telefone);
            imprimirData(U->data_cadastro);
            printf("\n");
        }
    } else if (opc == 2) {
        char termo[101];
        printf("Digite parte do nome: ");
        lerLinha(termo, sizeof(termo));
        int found = 0;
        for (int i=0;i<nUsuarios;i++) {
            if (strcasestr(usuarios[i].nome, termo) != NULL) {
                Usuario *U = &usuarios[i];
                printf("Matrícula: %d | Nome: %s | Curso: %s | Telefone: %s | Cadastro: ", U->matricula, U->nome, U->curso, U->telefone);
                imprimirData(U->data_cadastro);
                printf("\n");
                found++;
            }
        }
        if (!found) printf("Nenhum usuário encontrado.\n");
    } else {
        printf("Opção inválida.\n");
    }
}

/* --- Relatórios avançados --- */

void relatorioLivrosMaisEmprestados() {
    // cria um array de índices e ordena decrescente por contadorEmprestimos
    if (nLivros == 0) { printf("Não há livros cadastrados.\n"); return; }
    int idxs[MAX_LIVROS];
    for (int i=0;i<nLivros;i++) idxs[i] = i;
    // bubble sort simples (OK para quantidades didáticas)
    for (int i=0;i<nLivros-1;i++) for (int j=0;j<nLivros-1-i;j++) {
        if (livros[idxs[j]].contadorEmprestimos < livros[idxs[j+1]].contadorEmprestimos) {
            int tmp = idxs[j]; idxs[j] = idxs[j+1]; idxs[j+1] = tmp;
        }
    }
    printf("\n--- Relatório: Livros mais emprestados ---\n");
    int limite = (nLivros < 10) ? nLivros : 10;
    for (int i=0;i<limite;i++) {
        Livro *L = &livros[idxs[i]];
        printf("%d. Código %d | %s | Autor: %s | Emprestado %d vezes\n", i+1, L->codigo, L->titulo, L->autor, L->contadorEmprestimos);
    }
}

void relatorioUsuariosComAtraso() {
    Data hoje = today();
    int found = 0;
    printf("\n--- Relatório: Usuários com empréstimos em atraso (hoje: ");
    imprimirData(hoje); printf(") ---\n");
    for (int i=0;i<nEmprestimos;i++) {
        Emprestimo *E = &emprestimos[i];
        if (E->status == ATIVO) {
            if (compararDatas(E->dataPrevistaDevolucao, hoje) < 0) {
                // atraso
                int idxU = buscarIndiceUsuarioPorMatricula(E->matriculaUsuario);
                int idxL = buscarIndiceLivroPorCodigo(E->codigoLivro);
                printf("Emp: %d | Usuário: %d", E->codigoEmprestimo, E->matriculaUsuario);
                if (idxU != -1) printf(" (%s)", usuarios[idxU].nome);
                printf(" | Livro: %d", E->codigoLivro);
                if (idxL != -1) printf(" (%s)", livros[idxL].titulo);
                printf(" | Prev. Devolução: "); imprimirData(E->dataPrevistaDevolucao);
                printf("\n");
                found++;
            }
        }
    }
    if (!found) printf("Nenhum usuário com empréstimo em atraso.\n");
}

/* Busca avançada combinando critérios (título, autor, ano range, editora) */
void buscaAvancada() {
    limparBuffer();
    char titulo[101], autor[81], editora[61];
    int anoMin = -1, anoMax = -1;

    printf("\nBusca avançada (pressione ENTER para ignorar um campo)\n");
    printf("Título (parte): "); lerLinha(titulo, sizeof(titulo));
    printf("Autor (parte): "); lerLinha(autor, sizeof(autor));
    printf("Editora (parte): "); lerLinha(editora, sizeof(editora));
    printf("Ano mínimo (0 para ignorar): ");
    if (scanf("%d", &anoMin) != 1) { limparBuffer(); anoMin = -1; }
    printf("Ano máximo (0 para ignorar): ");
    if (scanf("%d", &anoMax) != 1) { limparBuffer(); anoMax = -1; }
    limparBuffer();

    int found = 0;
    for (int i=0;i<nLivros;i++) {
        Livro *L = &livros[i];
        if (strlen(titulo) > 0 && strcasestr(L->titulo, titulo) == NULL) continue;
        if (strlen(autor) > 0 && strcasestr(L->autor, autor) == NULL) continue;
        if (strlen(editora) > 0 && strcasestr(L->editora, editora) == NULL) continue;
        if (anoMin > 0 && L->ano_publicacao < anoMin) continue;
        if (anoMax > 0 && L->ano_publicacao > anoMax) continue;
        printf("Código: %d | %s | %s | %d | Disponíveis: %d/%d\n", L->codigo, L->titulo, L->autor, L->ano_publicacao, L->exemplares_disponiveis, L->total_exemplares);
        found++;
    }
    if (!found) printf("Nenhum livro encontrado com os critérios.\n");
}

/* Renovação de empréstimo: adiciona 7 dias se não estiver atrasado e se for ativo */
void renovarEmprestimo() {
    int cod;
    printf("Renovar empréstimo\nCódigo do empréstimo: ");
    if (scanf("%d", &cod) != 1) { limparBuffer(); printf("Entrada inválida.\n"); return; }
    int idx = -1;
    for (int i=0;i<nEmprestimos;i++) if (emprestimos[i].codigoEmprestimo == cod) { idx = i; break; }
    if (idx == -1) { printf("Empréstimo não encontrado.\n"); limparBuffer(); return; }
    Emprestimo *E = &emprestimos[idx];
    if (E->status == DEVOLVIDO) { printf("Empréstimo já foi devolvido.\n"); limparBuffer(); return; }
    Data hoje_data = today();
    if (compararDatas(E->dataPrevistaDevolucao, hoje_data) < 0) {
        printf("Empréstimo está em atraso. Não é possível renovar.\n");
        limparBuffer(); return;
    }
    if (E->renovacoes >= 2) {
        printf("Limite de renovações atingido (2).\n");
        limparBuffer(); return;
    }
    E->dataPrevistaDevolucao = adicionarDias(E->dataPrevistaDevolucao, 7);
    E->renovacoes += 1;
    salvarEmprestimos();
    printf("Renovação efetuada. Nova data prevista: ");
    imprimirData(E->dataPrevistaDevolucao);
    printf("\n");
    limparBuffer();
}

/* --- Menu principal e submenus --- */

void menuLivros() {
    int opc;
    do {
        printf("\n--- Menu Livros ---\n");
        printf("1 - Cadastrar livro\n2 - Listar livros\n3 - Pesquisar livros\n4 - Relatório: livros mais emprestados\n0 - Voltar\nEscolha: ");
        if (scanf("%d", &opc) != 1) { limparBuffer(); printf("Entrada inválida.\n"); opc = -1; continue; }
        limparBuffer();
        if (opc == 1) cadastrarLivro();
        else if (opc == 2) listarLivros();
        else if (opc == 3) pesquisarLivrosMenu();
        else if (opc == 4) relatorioLivrosMaisEmprestados();
    } while (opc != 0);
}

void menuUsuarios() {
    int opc;
    do {
        printf("\n--- Menu Usuários ---\n");
        printf("1 - Cadastrar usuário\n2 - Listar usuários\n3 - Pesquisar usuários\n0 - Voltar\nEscolha: ");
        if (scanf("%d", &opc) != 1) { limparBuffer(); printf("Entrada inválida.\n"); opc = -1; continue; }
        limparBuffer();
        if (opc == 1) cadastrarUsuario();
        else if (opc == 2) listarUsuarios();
        else if (opc == 3) pesquisarUsuariosMenu();
    } while (opc != 0);
}

void menuEmprestimos() {
    int opc;
    do {
        printf("\n--- Menu Empréstimos ---\n");
        printf("1 - Realizar empréstimo\n2 - Realizar devolução\n3 - Listar empréstimos ativos\n4 - Renovar empréstimo\n5 - Relatório: usuários com atraso\n0 - Voltar\nEscolha: ");
        if (scanf("%d", &opc) != 1) { limparBuffer(); printf("Entrada inválida.\n"); opc = -1; continue; }
        limparBuffer();
        if (opc == 1) realizarEmprestimo();
        else if (opc == 2) realizarDevolucao();
        else if (opc == 3) listarEmprestimosAtivos();
        else if (opc == 4) renovarEmprestimo();
        else if (opc == 5) relatorioUsuariosComAtraso();
    } while (opc != 0);
}

void menuRelatorios() {
    int opc;
    do {
        printf("\n--- Menu Relatórios ---\n");
        printf("1 - Livros mais emprestados\n2 - Usuários com empréstimos em atraso\n3 - Busca avançada de livros\n0 - Voltar\nEscolha: ");
        if (scanf("%d", &opc) != 1) { limparBuffer(); printf("Entrada inválida.\n"); opc = -1; continue; }
        limparBuffer();
        if (opc == 1) relatorioLivrosMaisEmprestados();
        else if (opc == 2) relatorioUsuariosComAtraso();
        else if (opc == 3) buscaAvancada();
    } while (opc != 0);
}

void salvarTudo() {
    salvarLivros();
    salvarUsuarios();
    salvarEmprestimos();
    printf("Dados salvos.\n");
}

void menuPrincipal() {
    carregarDados();
    int opc;
    do {
        printf("\n=== Sistema de Gerenciamento de Biblioteca ===\n");
        printf("1 - Livros\n2 - Usuários\n3 - Empréstimos\n4 - Relatórios\n5 - Salvar dados agora\n0 - Sair\nEscolha: ");
        if (scanf("%d", &opc) != 1) { limparBuffer(); printf("Entrada inválida.\n"); opc = -1; continue; }
        limparBuffer();
        if (opc == 1) menuLivros();
        else if (opc == 2) menuUsuarios();
        else if (opc == 3) menuEmprestimos();
        else if (opc == 4) menuRelatorios();
        else if (opc == 5) salvarTudo();
    } while (opc != 0);
    // antes de sair, salvar automaticamente
    salvarTudo();
    printf("Saindo... Obrigado!\n");
}

/* --- main --- */

int main() {
    // carregarDados() já é chamada em menuPrincipal
    menuPrincipal();
    return 0;
}
