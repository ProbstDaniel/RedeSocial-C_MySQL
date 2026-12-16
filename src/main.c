#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <mysql/mysql.h> //funções vindas do libmysqlclient

// Configurações de conexão com o MySQL no WSL
//facilita a função de conexão deixando os valores fixos
#define DB_HOST "127.0.0.1"
#define DB_USER "root"
#define DB_PASS "123"
#define DB_NAME "sistemaMensagens"
#define DB_PORT 3306

// Estrutura de dados do usuário 
typedef struct
{
    char cpf[12];   
    char nome[101]; 
    int ehAdmin;
    int logado;
} Usuario;
/*
tamanho = 12 ao invés de 11 em CPF
e tamanho = 101 ao invés de 100 para o '/0' no final.
evita buffer overflow (strcpy)
*/

// FUNÇÕES DE CONEXÃO E UTILITÁRIOS DE TERMINAL

//.1
MYSQL *conectar_banco(void) //função chamada na main para conectar o banco
{
    // aloca memória para estrutura principal de controle da conexão
    MYSQL *conn = mysql_init(NULL);
    if (conn == NULL)
    { // NULL se faltar memória
        fprintf(stderr, "Erro critico: falha ao alocar estrutura MYSQL.\n");
        return NULL;
    }

    // faz conexão com o servidor e autentica usuário e senha, e seleciona o banco
    //  "use sistemaMensagens"
    if (mysql_real_connect(conn, DB_HOST, DB_USER, DB_PASS, DB_NAME, DB_PORT, NULL, 0) == NULL)
    {
        fprintf(stderr, "Erro ao conectar no MySQL: %s\n", mysql_error(conn)); // dá erro e mysql_error(conn) imprime o erro dado no Servidor mysql
        mysql_close(conn);                                                     // libera a memória alocada antes no mysql_init
        return NULL;
    }

    // garante que não seja feita codificação em latin
    // permite usar á, ç, ã
    if (mysql_set_character_set(conn, "utf8mb4") != 0)
    {
        fprintf(stderr, "Aviso: falha ao definir utf8mb4: %s\n", mysql_error(conn));
    }

    return conn;
}

//.2
int executar_comando(MYSQL *conn, const char *query) // serve para facilitar logica dos IF's
{
    if (mysql_query(conn, query) != 0)
    { // querys para o servidor executar (insert, update, delete)
        fprintf(stderr, "\n[Erro SQL]: %s\n", mysql_error(conn));
        return 0;
    }
    return 1; // retorna verdadeiro com 1
}

//.3
void escapar_texto(MYSQL *conn, const char *origem, char *destino) // evita sql Injection
{
    mysql_real_escape_string(conn, destino, origem, strlen(origem));
}
// palavras como 'joao D'Avila' fecham a string antes do necessário -> brecha pra SQL injection
//  correção é feita substituindo ' por \' que nos comandos sql são interpretados corretamente

//.4
void ler_texto(const char *prompt, char *buffer, size_t tamanho)
{
    printf("%s", prompt);
    if (fgets(buffer, (int)tamanho, stdin) != NULL)
    {
        size_t len = strlen(buffer);
        if (len > 0 && buffer[len - 1] == '\n')
        {
            buffer[len - 1] = '\0';
        }
        else
        {
            int c;
            while ((c = getchar()) != '\n' && c != EOF)
                ;
        }
    }
    else
    {
        buffer[0] = '\0';
    }
}
// não dá pra usar scanf, pois ele para no primeiro espaço em branco
// fgets lê a linha inteira dentro do limite (tam - 1).
//  Se Enter ('\n') é o ultimo caracter, troca para '\0'
// else trata se o usuário digitou mais do que deveria no buffer -> descarta o excesso

//.5
int ler_inteiro(const char *prompt)
{
    char buf[32];
    ler_texto(prompt, buf, sizeof(buf));
    return atoi(buf);
} // lê a entrada quando é numero e converte ela pra string com o atoi -> atoi retorna 0 quando é invalido

// CONTA E AUTENTICAÇÃO

// 1.1Cadastrar usuário
void cadastrar_usuario(MYSQL *conn)
{
    char cpf[12], nome[101], email[101], senha[65];

    // são o nome,email e senha escapa, com o dobro do tamanho caso enha diversos ' no texto para evitar sql injection
    char nome_esc[205], email_esc[205], senha_esc[135];
    char query[1024];

    printf("\n--- CADASTRO DE USUARIO ---\n");
    ler_texto("CPF (11 digitos): ", cpf, sizeof(cpf));
    // verifica antes de ser inserido se tem 11 digitos no cpf
    if (strlen(cpf) != 11)
    {
        printf("Erro: o CPF deve conter exatamente 11 digitos.\n");
        return;
    }

    ler_texto("Nome completo: ", nome, sizeof(nome));
    while(strlen(nome) < 2){
        printf("Nome muito curto\n");
        ler_texto("Nome completo: ", nome, sizeof(nome));
    }
    ler_texto("E-mail: ", email, sizeof(email));
    while(strlen(email) < 5){
        printf("E-mail muito curto\n");
        ler_texto("E-mail: ", email, sizeof(email));
    }
    ler_texto("Senha: ", senha, sizeof(senha));
    while(strlen(senha) < 3){
        printf("Senha muito curta\n");
        ler_texto("Senha: ", senha, sizeof(senha));
    }

    // transforma os vetores normais em escapes
    escapar_texto(conn, nome, nome_esc);
    escapar_texto(conn, email, email_esc);
    escapar_texto(conn, senha, senha_esc);

    // Verifica previamente se o CPF ou o E-mail já existem no banco
    snprintf(query, sizeof(query),
             "SELECT CPF, email FROM Usuario WHERE CPF = '%s' OR email = '%s';",
             cpf, email_esc);

    if (mysql_query(conn, query) == 0)
    {
        MYSQL_RES *res = mysql_store_result(conn); // guarda o resultado na RAM

        if (res != NULL && mysql_num_rows(res) > 0)
        { // se houver resultado verifica se foi o email ou CPF que deram erro
            MYSQL_ROW row = mysql_fetch_row(res);
            if (strcmp(row[0], cpf) == 0)
            { // se as duas strings forem identicas retorna 0
                printf("Erro: este CPF ja esta cadastrado no sistema.\n");
                // CPF já usado
            }
            else
            { // se não for o CPF então foi o email
                printf("Erro: este e-mail ja esta em uso por outra conta.\n");
            }
            mysql_free_result(res);
            return;
        }
        if (res != NULL)
            mysql_free_result(res); // libera o resultado da RAM
    }

    snprintf(query, sizeof(query),
             "INSERT INTO Usuario (CPF, nome, email, senha,ehAdmin) "
             "VALUES ('%s', '%s', '%s', '%s', FALSE);",
             cpf, nome_esc, email_esc, senha_esc);
    // formata da forma adequada a query

    // função executar_comando retorna 1 se for verdadeira (sintaxe e inserção com sucesso)
    if (executar_comando(conn, query))
    {
        printf("Usuario '%s' cadastrado com sucesso!\n", nome);
    }
    else
    { // executar_comando == 0 -> algum erro no server mysql
        printf("Falha ao cadastrar (verifique se o CPF ou e-mail ja estao em uso).\n");
    }
}

// 1.2 Fazer Login
void fazer_login(MYSQL *conn, Usuario *usuario)
{ // recebe o ponteiro da conexão e ponteiro do struct usuário
    // aqui só a senha precisa de escape (possibilidade caracteres especiais)
    char cpf[12], senha[65], senha_esc[135];
    char query[512];
    // senha e cpf com byte extra para o '/0'

    printf("\n--- LOGIN ---\n");
    ler_texto("CPF: ", cpf, sizeof(cpf));
    ler_texto("Senha: ", senha, sizeof(senha));
    escapar_texto(conn, senha, senha_esc);

    snprintf(query, sizeof(query),
             "SELECT nome, ehAdmin, ativo FROM Usuario "
             "WHERE CPF = '%s' AND senha = '%s';",
             cpf, senha_esc);
    // substitui o '%s' do cpf e senha de escape na query

    if (mysql_query(conn, query) != 0)
    {                                                              // no mysql retorno 0 = sucesso
        fprintf(stderr, "Erro no login: %s\n", mysql_error(conn)); // != 0 printa o erro dado no servidor mysql
        return;
    }

    // resultado do select
    MYSQL_RES *res = mysql_store_result(conn); // transfere a tabela da consulta pra RAM
    MYSQL_ROW row = mysql_fetch_row(res);      // extrai a proxima linha da tabela -> cpf = chave primária -> 0 ou 1 linha de consulta
    // row gerada por mysql_fetch_row é como um vetor, cada indice uma coluna

    if (row == NULL)
    { // nenhuma tupla condiz com o cpf
        printf("CPF ou senha incorretos.\n");
        mysql_free_result(res); // libera o resultado obtido
        return;
    }

    int ativo = atoi(row[2]); // tranforma o char em int para verificar se é ativo (caso row != Null)
    if (!ativo)
    {
        printf("Acesso negado: conta desativada pelo administrador\n");
        mysql_free_result(res); // libera o resultado obtido
        return;
    }

    strcpy(usuario->cpf, cpf);       // copia o cpf pro struct
    strcpy(usuario->nome, row[0]);   // copia o nome pro struct
    usuario->ehAdmin = atoi(row[1]); // copia o booleano ehAdmin pro struct
    usuario->logado = 1;
    // coloca como logado -> logado = 1 -> loop na main entende que o usuário foi autenticado

    if (usuario->ehAdmin)
    {
        printf("\nBem-vindo(a), %s! [ADMINISTRADOR]\n", usuario->nome);// so imprime administrador se ehAdmin != 0
    }
    else
    {
        printf("\nBem-vindo(a), %s!\n", usuario->nome);
    } 
    mysql_free_result(res);
}

// Consultar, editar e inativar dados da conta

// 2.1
void gerenciar_minha_conta(MYSQL *conn, Usuario *usuario)
{
    char query[1024];
    snprintf(query, sizeof(query),
             "SELECT CPF, nome, email, dataCadastro, ehAdmin, ativo "
             "FROM Usuario WHERE CPF = '%s';",
             usuario->cpf); // substitui o cpf do struct usuário no Select

    if (mysql_query(conn, query) != 0)
    {
        fprintf(stderr, "Erro ao achar dados: %s\n", mysql_error(conn));
        return;
    }

    MYSQL_RES *res = mysql_store_result(conn); // tabela na RAM
    MYSQL_ROW row = mysql_fetch_row(res);      // cpf = PK -> 1 linha ou tabela vazia
    if (row != NULL)
    {
        printf("\n--- MEUS DADOS ---\n");
        printf("CPF:           %s\n", row[0]);
        printf("Nome:          %s\n", row[1]);
        printf("E-mail:        %s\n", row[2]);
        printf("Cadastro em:   %s\n", row[3]);
        if (atoi(row[4]) == 1) printf("Administrador: Sim\n");
        else printf("Administrador: Nao\n");
        if (atoi(row[5]) == 1) printf("Status:        Ativo\n");
        else printf("Status:        Inativo\n");
    }
    mysql_free_result(res);

    printf("\n");
    printf("1 - Alterar Nome\n");
    printf("2 - Alterar E-mail\n");
    printf("3 - Alterar Senha\n");
    printf("0 - Voltar\n");
    int op = ler_inteiro("Escolha: ");
    while ((op > 3) || (op < 0))
    {
        op = ler_inteiro("Opção invalida, digite novamente: ");
    }

    // alterar nome
    if (op == 1)
    {
        char novo_nome[101], novo_nome_esc[205];

        ler_texto("Novo nome: ", novo_nome, sizeof(novo_nome));
        escapar_texto(conn, novo_nome, novo_nome_esc);
        snprintf(query, sizeof(query),
                 "UPDATE Usuario SET nome = '%s' WHERE CPF = '%s';",
                 novo_nome_esc, usuario->cpf);
        if (executar_comando(conn, query) == 1)
        { // retorna 1 se executar_comando der certo (logica contrária do mysql_query)
            strcpy(usuario->nome, novo_nome);
            printf("Nome atualizado!\n");
        }
    }

    // alterar email
    else if (op == 2)
    {
        char novo_email[101], novo_email_esc[205];

        ler_texto("Novo e-mail: ", novo_email, sizeof(novo_email));
        escapar_texto(conn, novo_email, novo_email_esc);

        // Verifica se outra conta já usa esse e-mail
        snprintf(query, sizeof(query),
                 "SELECT CPF FROM Usuario WHERE email = '%s' AND CPF <> '%s';",
                 // tuplas onde email ou cpf é diferente
                 novo_email_esc, usuario->cpf);

        if (mysql_query(conn, query) == 0)
        {
            MYSQL_RES *res_email = mysql_store_result(conn);
            if (res_email != NULL && mysql_num_rows(res_email) > 0)
            { // se houver resultado na tabela então email tá em uso
                printf("Erro: este e-mail ja esta em uso por outra conta.\n");
                mysql_free_result(res_email);
                return;
            }
            if (res_email != NULL)
                mysql_free_result(res_email);
        }

        snprintf(query, sizeof(query),
                 "UPDATE Usuario SET email = '%s' WHERE CPF = '%s';",
                 novo_email_esc, usuario->cpf);
        if (executar_comando(conn, query))
        {
            printf("E-mail atualizado!\n");
        }
    }

    // alterar senha
    else if (op == 3)
    {
        char nova_senha[65], novas_senha_esc[135];

        ler_texto("Nova senha: ", nova_senha, sizeof(nova_senha));
        escapar_texto(conn, nova_senha, novas_senha_esc);

        snprintf(query, sizeof(query),
                 "UPDATE Usuario SET senha = '%s' WHERE CPF = '%s';",
                 novas_senha_esc, usuario->cpf);

        if (executar_comando(conn, query))
        {
            printf("Senha atualizada!\n");
        }
    }
}

// FUNÇÕES AUXILIARES DE VALIDAÇÃO

// 3.1
//  Verifica se um usuário pertence a um grupo ativo
int usuario_pertence_grupo_ativo(MYSQL *conn, const char *cpf, int idGrupo)
{
    char query[256];
    snprintf(query, sizeof(query),
             "SELECT mg.cpfUsuario FROM membroGrupo mg "
             "JOIN Grupo g ON mg.idGrupo = g.idGrupo "
             "WHERE mg.cpfUsuario = '%s' AND mg.idGrupo = %d AND g.ativo = TRUE;",
             cpf, idGrupo);
             //join grupo, usuario, e membro grupo -> consulta vazia -> não pertence
    // join de Grupo e membro grupo -> pega o cpf nas tuplas onde
    //  o id da tabela grupo e membro grupo é igual e o grupo é ativo

    if (mysql_query(conn, query) != 0) // erro query
        return 0;
    MYSQL_RES *res = mysql_store_result(conn); // RAM
    if (res == NULL)                           // tabela vazia
        return 0;

    int pertence = 0;
    if (mysql_num_rows(res) > 0)
        pertence = 1;
    mysql_free_result(res); // libera a memoria alocada na RAM
    return pertence;
}

// AMIZADES, GRUPOS E DENÚNCIAS

// 4.1
void listar_amigos(MYSQL *conn, const char *meu_cpf)
{
    char query[512];
    snprintf(query, sizeof(query),
             "SELECT u.nome, u.email "
             "FROM Amizade a "
             "JOIN Usuario u ON a.cpfUsuario2 = u.CPF "
             "WHERE a.cpfUsuario1 = '%s' AND u.ativo = TRUE "
             "UNION "
             "SELECT u.nome, u.email "
             "FROM Amizade a "
             "JOIN Usuario u ON a.cpfUsuario1 = u.CPF "
             "WHERE a.cpfUsuario2 = '%s' AND u.ativo = TRUE "
             "ORDER BY nome ASC;",
             meu_cpf, meu_cpf);

    //primeiro: cpfUsuario2 join CPF where cpfUsuario1 = meuCPF -> pega o nome das pessoas que eu adicionei
    //Segundo: cpfUsuario2 join CPF where cpfUsuario2 = meuCPF-> pega o nome das pessoas que me adicionaram

    // primeiro consulta os amigos que "eu" adicionei -> cpfUsuario1 = meuCPF
    // depois consulta quando "eu" fui adicionado -> cpfUsuario2 = meuCPf
    // Union tirar as duplicadase junta as listas

    if (mysql_query(conn, query) != 0)
    {
        fprintf(stderr, "Erro ao listar amigos: %s\n", mysql_error(conn));
        return;
    }

    MYSQL_RES *res = mysql_store_result(conn);
    MYSQL_ROW row;
    printf("\n--- MEUS AMIGOS ---\n");
    if (mysql_num_rows(res) == 0) // tabela vazia
    {
        printf("Voce ainda nao possui amigos cadastrados.\n");
    }
    else
    {
        while ((row = mysql_fetch_row(res)) != NULL) // percorre linha a linha com o while
        {
            printf(" - Nome: %s | E-mail: %s\n", row[0], row[1]);
            // a cada linha pega a coluna 1 do select(nome) e coluna 2(email)
        }
    }
    mysql_free_result(res);
}

// 4.2
void adicionar_amigo(MYSQL *conn, const char *meu_cpf)
{
    char email_amigo[101], email_esc[205], cpf_amigo[12], nome_amigo[101];
    char query[512];

    ler_texto("E-mail do usuario para adicionar: ", email_amigo, sizeof(email_amigo));
    if (strlen(email_amigo) == 0) // digitou enter direto
    {
        printf("Informe um e-mail valido.\n");
        return;
    }

    escapar_texto(conn, email_amigo, email_esc); // adequa/ escapa o texto

    // Busca o CPF e o status ativo do usuário dono desse e-mail
    snprintf(query, sizeof(query),
             "SELECT CPF, nome, ativo FROM Usuario WHERE email = '%s';",
             email_esc);

    if (mysql_query(conn, query) != 0)
    {
        fprintf(stderr, "Erro ao buscar usuario: %s\n", mysql_error(conn));
        return;
    }

    MYSQL_RES *res = mysql_store_result(conn);
    MYSQL_ROW row = mysql_fetch_row(res);

    if (row == NULL) // tabela vazia
    {
        printf("Nenhum usuario encontrado com esse e-mail.\n");
        mysql_free_result(res);
        return;
    }

    strcpy(cpf_amigo, row[0]);  // copia o cpf do amigo com strcpy
    strcpy(nome_amigo, row[1]); // copia o nome
    int ativo = atoi(row[2]);   // status de ativo
    mysql_free_result(res);

    if (!ativo) // primeiro verifica se está desativado
    {
        printf("Este usuario esta com a conta desativada.\n");
        return; //
    }

    if (strcmp(cpf_amigo, meu_cpf) == 0) // verifica se cpf_amigo == meu_cpf
    {
        printf("Voce nao pode adicionar a si mesmo como amigo.\n");
        return;
    }

    // Verifica se a amizade já existe em qualquer uma das direções cpf1->cpf2 e cpf2->cpf1
    snprintf(query, sizeof(query),
             "SELECT 1 FROM Amizade "
             "WHERE (cpfUsuario1 = '%s' AND cpfUsuario2 = '%s') "
             "   OR (cpfUsuario1 = '%s' AND cpfUsuario2 = '%s');",
             meu_cpf, cpf_amigo, cpf_amigo, meu_cpf);

    if (mysql_query(conn, query) == 0)
    {
        MYSQL_RES *res_amz = mysql_store_result(conn);
        if (mysql_num_rows(res_amz) > 0) // se a tabela não estiver vazia -> amizade já existente
        {
            printf("Voces ja sao amigos!\n");
            mysql_free_result(res_amz);
            return; // para aqui -> return
        }
        mysql_free_result(res_amz);
    }

    //ja viu que tá ativa, não é autoAmizade, e não são amigos ainda
    //sempre ordem: cpfUsuario 1 - quem adicionou ; cpfUsuario2 - adicionado
    snprintf(query, sizeof(query), // senão insere (meu_cpf, cpf_amigo) na tabela amizade
             "INSERT INTO Amizade (cpfUsuario1, cpfUsuario2) VALUES ('%s', '%s');",
             meu_cpf, cpf_amigo);

    if (executar_comando(conn, query))
    { // função com return invertido do real -> verfica validade query
        printf("Amizade com %s adicionada com sucesso!\n", nome_amigo);
    }
}

// 4.3
void remover_amigo(MYSQL *conn, const char *meu_cpf)
{
    char email_amigo[101], email_esc[205], cpf_amigo[12];
    char query[512];

    ler_texto("E-mail do amigo que deseja remover: ", email_amigo, sizeof(email_amigo));
    escapar_texto(conn, email_amigo, email_esc);

    snprintf(query, sizeof(query),
             "SELECT CPF FROM Usuario WHERE email = '%s';",
             email_esc);
    // pega o CPF do email do amigo a ser removido

    if (mysql_query(conn, query) != 0)
        return;
    MYSQL_RES *res = mysql_store_result(conn); // RAM
    MYSQL_ROW row = mysql_fetch_row(res);      // guarda a consulta numa variavel

    if (row == NULL) // consulta vazia
    {
        printf("E-mail nao encontrado.\n");
        mysql_free_result(res);
        return; // acaba a função aqui se a consulta for vazia
    }

    strcpy(cpf_amigo, row[0]); // copia a coluna CPF pra variavel cpf_amigo
    mysql_free_result(res);

    snprintf(query, sizeof(query),
             "DELETE FROM Amizade "
             "WHERE (cpfUsuario1 = '%s' AND cpfUsuario2 = '%s') "
             "   OR (cpfUsuario1 = '%s' AND cpfUsuario2 = '%s');",
             meu_cpf, cpf_amigo, cpf_amigo, meu_cpf);
    // usa um delete bidirecional - ou eu adicionei ou meu amigo adicionou

    if (executar_comando(conn, query))
    {
        if (mysql_affected_rows(conn) > 0) // verifica no servidor se houve linhas modificadas de fato (apagadas)
        {
            printf("Amizade removida.\n");
        }
        else
        {
            // se nenhuma alteração ocorreu indica que nem amizade tinha
            printf("Voces nao possuem amizade registrada.\n");
        }
    }
}

// 4.4
void menu_amizades(MYSQL *conn, Usuario *usuario)
{
    int op = -1;
    while (op != 0) // um menu de opções normal com um loop infinito -> sai em 0
    {               // porém se apertar algo diferente das opções e 0 -> vira 0
        printf("\n=== AMIZADES ===\n");
        printf("1 - Listar meus amigos\n");
        printf("2 - Adicionar amigo\n");
        printf("3 - Desfazer amizade\n");
        printf("0 - Voltar\n");
        op = ler_inteiro("Escolha: ");

        // usa as funções criadas para
        if (op == 1)
            listar_amigos(conn, usuario->cpf);
        else if (op == 2)
            adicionar_amigo(conn, usuario->cpf);
        else if (op == 3)
            remover_amigo(conn, usuario->cpf);
        else if (op != 0)
            printf("Opcao invalida.\n");
    }
}

// 5.1
//  Busca CPF e nome de um usuário ATIVO a partir do e-mail
int buscar_usuario_ativo_por_email(MYSQL *conn, const char *email, char *cpf_destino, char *nome_destino)
{//função feita para facilitar durante criação e administração de grupos, além de funções de administrador
    char email_esc[205], query[512];
    escapar_texto(conn, email, email_esc);

    snprintf(query, sizeof(query),
             "SELECT CPF, nome FROM Usuario WHERE email = '%s' AND ativo = TRUE;",
             email_esc);
    // pega cpf e nome com o email -> unique

    if (mysql_query(conn, query) != 0) // executa query e ve se da erro
        return 0;
    MYSQL_RES *res = mysql_store_result(conn); // resultado query RAM
    if (res == NULL)                           // tabela vazia
        return 0;

    MYSQL_ROW row = mysql_fetch_row(res);
    if (row == NULL) // ninguem tem esse email sendo ativo
    {
        mysql_free_result(res);
        return 0;
    }

    strcpy(cpf_destino, row[0]); // copia o CPF procurado
    if (nome_destino != NULL)    // se o nome nao for nulo copia o nome também
    {
        strcpy(nome_destino, row[1]);
    }
    mysql_free_result(res);
    return 1;
}

// 5.2
//  Cadastrar grupo de conversa e incluir membros iniciais
void criar_grupo(MYSQL *conn, Usuario *usuario)
{
    char nome[101], nome_esc[205], query[512];

    printf("\n--- CRIAR NOVO GRUPO ---\n");
    ler_texto("Nome do grupo: ", nome, sizeof(nome));
    if (strlen(nome) == 0) // digitou enter sem texto
    {
        printf("O nome do grupo nao pode ser vazio.\n");
        return; // volta pro menu de grupo
    }

    escapar_texto(conn, nome, nome_esc); // nome != vazio -> escapa o nome
    snprintf(query, sizeof(query),
             "INSERT INTO Grupo (nome, cpfCriador) VALUES ('%s', '%s');",
             nome_esc, usuario->cpf);
    // insere o nome e o cpf do criador , idGrupo auto_increment e ativo 1 por padrão

    if (!executar_comando(conn, query)) // erro query
        return;

    int idGrupo = (int)mysql_insert_id(conn); // função da <mysql/mysql.h>
    // pega o id do auto_increment do insert exatamente anterior

    // O criador é automaticamente incluído como membro do grupo
    snprintf(query, sizeof(query),
             "INSERT INTO membroGrupo (idGrupo, cpfUsuario) VALUES (%d, '%s');",
             idGrupo, usuario->cpf);
    executar_comando(conn, query);
    // garante a inserção do criador como membro antes de qualquer coisa

    printf("Grupo '%s' criado com sucesso! (ID: %d)\n", nome, idGrupo);

    // Inclusão opcional de outros membros por e-mail
    // entra num loop infinito (a não ser que digite fim)
    while (1)
    {
        char email_membro[101], cpf_membro[12], nome_membro[101];

        ler_texto("E-mail do usuario para adicionar (ou 'fim' para encerrar): ",
                  email_membro, sizeof(email_membro));
        if (strcmp(email_membro, "fim") == 0)
            break;

        if (buscar_usuario_ativo_por_email(conn, email_membro, cpf_membro, nome_membro) == 0)
        {
            printf("Usuario inexistente ou inativo.\n");
            continue;
        }
        if (strcmp(cpf_membro, usuario->cpf) == 0) // compara strings -> identicas -> retorna 0
        {
            printf("Voce ja foi incluido como criador.\n");
            continue;
        }

        snprintf(query, sizeof(query),
                 "INSERT IGNORE INTO membroGrupo (idGrupo, cpfUsuario) VALUES (%d, '%s');",
                 idGrupo, cpf_membro);
        // ignora se a chave primaria composta estiver duplicada -> verificação está mais pra frente
        // se eles já existirem ao invés de dar erro de entrada duplicada só não acontece nada

        if (executar_comando(conn, query))
        {
            if (mysql_affected_rows(conn) > 0)
             // se mesmo ignorando linhas forem alteradas -> membro não era presente no grupo ainda
                printf("Membro %s (%s) adicionado!\n", nome_membro, email_membro);
            else
                printf("Usuario ja esta no grupo.\n"); // se ignorando não mudou nada
        }
    }
}

// 5.3
void listar_meus_grupos(MYSQL *conn, Usuario *usuario)
{
    char query[512];
    snprintf(query, sizeof(query),
             "SELECT g.idGrupo, g.nome, g.cpfCriador, g.ativo "
             "FROM membroGrupo mg "
             "JOIN Grupo g ON mg.idGrupo = g.idGrupo "
             "WHERE mg.cpfUsuario = '%s' "
             "ORDER BY g.idGrupo ASC;",
             usuario->cpf);
    // pega o id, nome,CPfcriador e estatus de ativo do grupo
    // que tenha o mesmo idGrupo no join e o participante do grupo tenha o CPF selecionado

    if (mysql_query(conn, query) != 0)
    {
        fprintf(stderr, "Erro ao listar grupos: %s\n", mysql_error(conn));
        return;
    }

    MYSQL_RES *res = mysql_store_result(conn);
    MYSQL_ROW row;
    printf("\n--- MEUS GRUPOS ---\n");
    if (mysql_num_rows(res) == 0) // consulta vazia
    {
        printf("Voce nao participa de nenhum grupo.\n");
    }
    else
    {
        while ((row = mysql_fetch_row(res)) != NULL) // le tupla a tupla a consulta até o final
        
        {
            int sou_criador = (strcmp(row[2], usuario->cpf) == 0);
            // se cpfCriador = seuCPF -> sou_criador = 1
            // verifica tupla a tupla se sou_criador

            char status_str[15];
            if (atoi(row[3]) == 1)
                strcpy(status_str, "Ativo");
            else
                strcpy(status_str, "Desativado");

            if (sou_criador == 1)
            {
                printf(" - ID: %s | Nome: %s | Status: %s [CRIADOR]\n", row[0], row[1], status_str);
            }
            else
            {
                printf(" - ID: %s | Nome: %s | Status: %s\n", row[0], row[1], status_str);
            }
        }
    } // imprime idGrupo, nomeGrupo e statuc, e caso seja o criador sou_criador = 1 e aparece "[CRIADOR]"
    mysql_free_result(res);
}

// 5.4
void gerenciar_grupo_criado(MYSQL *conn, Usuario *usuario)
{
    int idGrupo = ler_inteiro("\nInforme o ID do grupo que deseja gerenciar: ");
    char query[512];

    snprintf(query, sizeof(query),
             "SELECT nome, cpfCriador, ativo FROM Grupo WHERE idGrupo = %d;",
             idGrupo);
    // pega todos dados grupo

    if (mysql_query(conn, query) != 0)
        return;
    MYSQL_RES *res = mysql_store_result(conn);
    MYSQL_ROW row = mysql_fetch_row(res);

    if (row == NULL)
    {
        printf("Grupo nao encontrado.\n");
        mysql_free_result(res);
        return;
    }

    //1 - verifica se o grupo não é do usuário
    if (strcmp(row[1], usuario->cpf) != 0) // compara seu CPF com criador para ver se voce pode gerenciar
    {
        printf("Acesso negado: apenas o criador do grupo pode gerencia-lo.\n");
        mysql_free_result(res);
        return;
    }

    //2 - verifica se não foi desativado
    if (!atoi(row[2])) // se o estatus estiver desativo não pode editar
    {
        printf("Este grupo foi desativado e nao pode ser editado.\n");
        mysql_free_result(res);
        return;
    }

    // gerenciando grupo - id - nome
    printf("\nGerenciando Grupo [%d - %s]\n", idGrupo, row[0]);
    mysql_free_result(res);

    int op = -1;
    while (op != 0) // operações a serem feitas usados as funções criadas anterioremente
    {
        printf("\n1 - Listar membros do grupo\n");
        printf("2 - Adicionar usuario ao grupo por e-mail \n");
        printf("3 - Remover usuario do grupo por e-mail \n");
        printf("4 - Alterar nome do grupo \n");
        printf("0 - Voltar\n");
        op = ler_inteiro("Escolha: ");

        if (op == 1)
        { // lista os membros atuais
            snprintf(query, sizeof(query),
                     "SELECT u.nome, u.email FROM membroGrupo mg "
                     "JOIN Usuario u ON mg.cpfUsuario = u.CPF "
                     "WHERE mg.idGrupo = %d ORDER BY u.nome;",
                     idGrupo); // pega nome, email e usuarios que estejam na tabela usuario e membro grupo
            if (mysql_query(conn, query) == 0)
            {
                MYSQL_RES *r_m = mysql_store_result(conn);
                MYSQL_ROW m;
                printf("\nMembros atuais:\n");
                while ((m = mysql_fetch_row(r_m)) != NULL)
                {
                    printf(" - %s (%s)\n", m[0], m[1]);
                    // printa nome e email
                }
                mysql_free_result(r_m);
            }
        }
        else if (op == 2) // adiciona usuario por email
        {
            char email_add[101], cpf_add[12], nome_add[101];
            ler_texto("E-mail do usuario a incluir: ", email_add, sizeof(email_add));
            if (!buscar_usuario_ativo_por_email(conn, email_add, cpf_add, nome_add)) // usa a função buscar_us_email q verifica se está ativo
            {
                printf("Usuario inexistente ou inativo.\n");
                continue;
            }
            snprintf(query, sizeof(query),
                     "INSERT IGNORE INTO membroGrupo (idGrupo, cpfUsuario) VALUES (%d, '%s');",
                     idGrupo, cpf_add);
            // usa a tecnica do insert ignore em membro grupo, ao inves de dar entrada duplicada apenas muda ou não a tabela
            if (executar_comando(conn, query))
            {
                if (mysql_affected_rows(conn) > 0) // alguma alteração feita
                    printf("Usuario %s incluido no grupo!\n", nome_add);
                else // nenhuma alteração feita
                    printf("Usuario ja pertence a este grupo.\n");
            }
        }
        else if (op == 3)
        { // remover usuário

            char email_rm[101], cpf_rm[12];
            ler_texto("E-mail do usuario a remover: ", email_rm, sizeof(email_rm));
            if (!buscar_usuario_ativo_por_email(conn, email_rm, cpf_rm, NULL)) // se usuário estiver desativado entra no if
            {
                // Caso a conta tenha sido desativada mas ainda conste no grupo, busca sem filtrar ativo
                char email_esc[205];
                escapar_texto(conn, email_rm, email_esc);
                snprintf(query, sizeof(query),
                         "SELECT CPF FROM Usuario WHERE email = '%s';", email_esc);

                if (mysql_query(conn, query) != 0)
                    continue;
                MYSQL_RES *r_cpf = mysql_store_result(conn);
                MYSQL_ROW rw = mysql_fetch_row(r_cpf);
                if (rw == NULL)
                { // tabela vazia -> email não bate
                    printf("E-mail nao encontrado.\n");
                    mysql_free_result(r_cpf);
                    continue;
                }
                strcpy(cpf_rm, rw[0]);
                mysql_free_result(r_cpf);
            }

            if (strcmp(cpf_rm, usuario->cpf) == 0) // não deixa se auto_remover
            {
                printf("O criador nao pode remover a si mesmo do grupo.\n");
                continue;
            }
            snprintf(query, sizeof(query),
                     "DELETE FROM membroGrupo WHERE idGrupo = %d AND cpfUsuario = '%s';",
                     idGrupo, cpf_rm);
            if (executar_comando(conn, query))
            {
                if (mysql_affected_rows(conn) > 0)
                    printf("Usuario removido do grupo!\n");
                else
                    printf("Usuario nao encontrado neste grupo.\n");
            }
        }
        else if (op == 4)
        { // altera nome do grupo
            char novo_nome[101], esc[202];
            ler_texto("Novo nome do grupo: ", novo_nome, sizeof(novo_nome));
            escapar_texto(conn, novo_nome, esc);
            snprintf(query, sizeof(query),
                     "UPDATE Grupo SET nome = '%s' WHERE idGrupo = %d;",
                     esc, idGrupo);
            if (executar_comando(conn, query))
                printf("Nome do grupo atualizado!\n");
        }
        else if (op != 0)
        {
            printf("Opcao invalida.\n");
        }
    }
}

// 5.5
void denunciar_em_grupo(MYSQL *conn, Usuario *usuario)
{
    int idGrupo = ler_inteiro("\nID do grupo onde ocorreu o problema: ");
    if (usuario_pertence_grupo_ativo(conn, usuario->cpf, idGrupo) == 0)
    {
        // antes de executar a denuncia verifica se o denunciante ta no grupo
        printf("Voce nao pertence a este grupo ou o grupo esta desativado.\n");
        return;
    }

    char email_denunciado[101], cpf_denunciado[12], nome_denunciado[101];
    char motivo[151], motivo_esc[305], query[1024];

    ler_texto("E-mail do usuario denunciado: ", email_denunciado, sizeof(email_denunciado));
    if (buscar_usuario_ativo_por_email(conn, email_denunciado, cpf_denunciado, nome_denunciado) == 0)
    {
        printf("Usuario inexistente ou inativo.\n"); // não dá pra denunciar alguem inativo
        return;
    }

    if (strcmp(cpf_denunciado, usuario->cpf) == 0) // não pode se auto_denunciar
    {
        printf("Voce nao pode denunciar a si mesmo.\n");
        return;
    }
    if (usuario_pertence_grupo_ativo(conn, cpf_denunciado, idGrupo) == 0)
    { // verifica se o denunciado tá no mesmo grupo
        printf("O usuario de email (%s) nao pertence a este grupo.\n", email_denunciado);
        return;
    }

    // se estiver ativo, e ambos estiverem no grupo -> motivo denuncia
    ler_texto("Motivo da denuncia (max 150 caracteres): ", motivo, sizeof(motivo));
    if (strlen(motivo) == 0) // enter sem nada -> sai da aba denuncia e volta para menu_grupo
    {
        printf("Informe um motivo valido.\n");
        return; // acaba aqui a função
    }

    escapar_texto(conn, motivo, motivo_esc); // motivo foi escrito de forma valida
    snprintf(query, sizeof(query),
             "INSERT INTO Denuncia (motivo, cpfDenunciante, cpfDenunciado, idGrupo) "
             "VALUES ('%s', '%s', '%s', %d);",
             motivo_esc, usuario->cpf, cpf_denunciado, idGrupo);
    // insere

    if (executar_comando(conn, query))
    {
        printf("Denuncia contra %s registrada com sucesso!\n", nome_denunciado);
    }
}

// 5.6
void menu_grupos(MYSQL *conn, Usuario *usuario)
{
    int op = -1;
    while (op != 0)
    {
        printf("\n=== GRUPOS DE CONVERSA ===\n");
        printf("1 - Listar meus grupos\n");
        printf("2 - Criar novo grupo \n");
        printf("3 - Gerenciar grupo criado por mim\n");
        printf("4 - Denunciar usuario (exige que voces estejam no mesmo grupo) \n");
        printf("0 - Voltar\n");
        op = ler_inteiro("Escolha: ");

        if (op == 1)
            listar_meus_grupos(conn, usuario);
        else if (op == 2)
            criar_grupo(conn, usuario);
        else if (op == 3)
            gerenciar_grupo_criado(conn, usuario);
        else if (op == 4)
            denunciar_em_grupo(conn, usuario);
        else if (op != 0)
            printf("Opcao invalida.\n");
    }
}

// Relatórios (requisitos 2.)

// 6.1 - Percentual de mensagens que cada usuário recebe
void percentual_msgs(MYSQL *conn)
{
    char query[512];
    int total_priv = 0;
    int total_grp = 0;

    // 1. Conta o total de mensagens privadas 
    if (mysql_query(conn, "SELECT COUNT(*) FROM mensagemUsuario;") == 0)
    {
        MYSQL_RES *r_priv = mysql_store_result(conn); // RAM
        MYSQL_ROW l_priv = mysql_fetch_row(r_priv);
        if (l_priv != NULL && l_priv[0] != NULL)
        //se a consulta não for vazia, e também não for nula, atribui o total a uma variável
        {
            total_priv = atoi(l_priv[0]);
        }
        mysql_free_result(r_priv);
    }

    // 2. Conta o total de entregas em grupos no sistema
    if (mysql_query(conn, "SELECT COUNT(*) FROM mensagemGrupo mg JOIN membroGrupo mb ON mg.idGrupo = mb.idGrupo;") == 0)
    {
        MYSQL_RES *r_grp = mysql_store_result(conn); // RAM
        MYSQL_ROW l_grp = mysql_fetch_row(r_grp);
        if (l_grp != NULL && l_grp[0] != NULL)
        {
            total_grp = atoi(l_grp[0]);
        }
        mysql_free_result(r_grp);
    }

    int total_mensagens = total_priv + total_grp;
    printf("\n--- 1. PERCENTUAL DE MENSAGENS RECEBIDAS (Total de entregas: %d) ---\n", total_mensagens);

    if (total_mensagens == 0) // verifica se total = 0 -> dividir por 0 gera erro
    {
        printf("Nenhuma mensagem cadastrada no sistema ainda.\n");
        return;
    }

    // 3. Percorre cada usuario e calcula (privado + grupo) / total_mensagens
    if (mysql_query(conn, "SELECT CPF, nome FROM Usuario ORDER BY nome ASC;") == 0)
    {
        MYSQL_RES *res_usuarios = mysql_store_result(conn);
        MYSQL_ROW usuario_row = mysql_fetch_row(res_usuarios);

        while (usuario_row != NULL)
        {
            //a cada iteração zera denovo as mensagens recebidas por cada usuário
            int priv_usuario = 0; 
            int grp_usuario = 0;

            // Privadas recebidas pelo CPF
            snprintf(query, sizeof(query),
                     "SELECT COUNT(*) FROM mensagemUsuario WHERE cpfDestinatario = '%s';",
                     usuario_row[0]);
            if (mysql_query(conn, query) == 0)
            {
                MYSQL_RES *r1 = mysql_store_result(conn);
                MYSQL_ROW l1 = mysql_fetch_row(r1);
                if (l1 != NULL && l1[0] != NULL)//se não for nulo nem vazio -> vai pra variavel
                {
                    priv_usuario = atoi(l1[0]);
                }
                mysql_free_result(r1);
            }

            // Mensagens de grupo recebidas pelo CPF
            snprintf(query, sizeof(query),
                     "SELECT COUNT(*) FROM mensagemGrupo mg "
                     "JOIN membroGrupo mb ON mg.idGrupo = mb.idGrupo "
                     "WHERE mb.cpfUsuario = '%s';",
                     usuario_row[0]);
            if (mysql_query(conn, query) == 0)
            {
                MYSQL_RES *r2 = mysql_store_result(conn);
                MYSQL_ROW l2 = mysql_fetch_row(r2);
                if (l2 != NULL && l2[0] != NULL)
                {
                    grp_usuario = atoi(l2[0]);
                }
                mysql_free_result(r2);
            }

            //soma o total e privado do usuario depois multiplica por 100 e dividide pelo total de mensagens
            int total_usuario = priv_usuario + grp_usuario; 
            double percentual = (total_usuario * 100.0) / total_mensagens;

            printf("CPF: %s | %s | Recebidas: %d | %.2f%%\n",
                   usuario_row[0], usuario_row[1], total_usuario, percentual);

            usuario_row = mysql_fetch_row(res_usuarios);
        }

        mysql_free_result(res_usuarios);
    }
}

// 6.2 - Usuários com mais amigos
void usuariosMaisAmigos(MYSQL *conn)
{
    char query[512];
    snprintf(query, sizeof(query),
             "SELECT u.CPF, u.nome, COUNT(a.cpfUsuario1) AS total_amigos "
             "FROM Usuario u "
             "LEFT JOIN Amizade a ON u.CPF = a.cpfUsuario1 OR u.CPF = a.cpfUsuario2 "
             "GROUP BY u.CPF, u.nome "
             "ORDER BY total_amigos DESC, u.nome ASC;");
            //left join preserve o usuário mesmo se ele não tiver amizades
            // join com or faz com que o cpf do usuario esteja associado
            //tanto a amizade que o proprio usuario adicionou
            //ou que foi adicionado
            
    if (mysql_query(conn, query) == 0)
    {
        MYSQL_RES *res = mysql_store_result(conn); // guarda RAM
        MYSQL_ROW c = mysql_fetch_row(res);      // onde consulta ficará guardada
        printf("\n--- 2. USUARIOS COM MAIS AMIGOS ---\n");
        while (c != NULL)
        { // enquanto as tuplas não acabam
            printf("CPF: %s | Nome: %s | Amigos: %s\n", c[0], c[1], c[2]);
            // CPF, Nome, Amigos
            c = mysql_fetch_row(res); // avança para a próxima linha da tabela
        }
        mysql_free_result(res); // libera da RAM
    }
}

// 6.3 - Quantidade de usuários em cada grupo
void usuariosGrupo(MYSQL *conn)
{
    char query[512];
    snprintf(query, sizeof(query),
             "SELECT g.idGrupo, g.nome, COUNT(mg.cpfUsuario) AS qtd_membros "
             "FROM Grupo g "
             "LEFT JOIN membroGrupo mg ON g.idGrupo = mg.idGrupo "
             "GROUP BY g.idGrupo, g.nome "
             "ORDER BY qtd_membros DESC, g.nome ASC;");
             //left join de Grupo com membroGrupo para conseguir nomeGrupo

    if (mysql_query(conn, query) == 0)
    {
        MYSQL_RES *res = mysql_store_result(conn); // RAM
        MYSQL_ROW linha = mysql_fetch_row(res);    // consulta -> qnt cpfs por nomeGp e idGrupo
        printf("\n--- 3. QUANTIDADE DE USUARIOS POR GRUPO ---\n");
        while (linha != NULL)
        {
            printf("Grupo [%s] %s | Membros: %s\n", linha[0], linha[1], linha[2]);
            // idGp, nomeGp, qtd_membros
            linha = mysql_fetch_row(res);//prox linha
        }
        mysql_free_result(res);
    }
}

// 6.4 - Usuários com mais de 3 denúncias
void usuariosMaisDenunciados(MYSQL *conn)
{
    char query[512];
    snprintf(query, sizeof(query),
             "SELECT u.CPF, u.nome, COUNT(d.idDenuncia) AS total_denuncias "
             "FROM Denuncia d "
             "JOIN Usuario u ON d.cpfDenunciado = u.CPF "
             "GROUP BY u.CPF, u.nome "
             "HAVING COUNT(d.idDenuncia) > 3 "
             "ORDER BY total_denuncias DESC;");

    if (mysql_query(conn, query) == 0)
    {
        MYSQL_RES *res = mysql_store_result(conn);//RAM
        MYSQL_ROW lin = mysql_fetch_row(res);//CPF, nome, e qtd denuncias
        printf("\n--- 4. USUARIOS COM MAIS DE 3 DENUNCIAS ---\n");
        if (mysql_num_rows(res) == 0)
        {
            printf("Nenhum usuario possui mais de 3 denuncias.\n");
        }
        else
        {
            while (lin != NULL)
            {
                printf("CPF: %s | %s | Denuncias: %s\n", lin[0], lin[1], lin[2]);
                //CPF, nome, qtd_den
                lin = mysql_fetch_row(res);//proxima linha
            }
        }
        mysql_free_result(res);
    }
}

//6.5 - Motivos mais comuns das denúncias
void motivosDenuncias(MYSQL *conn)
{
    char query[512];
    snprintf(query, sizeof(query),
             "SELECT motivo, COUNT(*) AS ocorrencias "
             "FROM Denuncia "
             "GROUP BY motivo "
             "ORDER BY ocorrencias DESC;");

    if (mysql_query(conn, query) == 0)
    {
        MYSQL_RES *res = mysql_store_result(conn);
        MYSQL_ROW lin = mysql_fetch_row(res);
        printf("\n--- 5. MOTIVOS MAIS COMUNS DE DENUNCIAS ---\n");
        if (mysql_num_rows(res) == 0)
        {
            printf("Nenhuma denuncia registrada.\n");
        }
        else
        {
            while (lin != NULL){ //enquanto as linhas da consulta não forem nulas continua
                printf("Ocorrencias: %s | Motivo: %s\n", lin[1], lin[0]);
                lin = mysql_fetch_row(res);//muda a linha
            }
        }
        mysql_free_result(res);
    }
}

// 6.6 - Usuarios em mais grupo
void qtd_usuariosGrupos(MYSQL *conn)
{
    char query[512];
    snprintf(query, sizeof(query),
             "SELECT u.CPF, u.nome, COUNT(mg.idGrupo) AS qtd_grupos "
             "FROM Usuario u "
             "LEFT JOIN membroGrupo mg ON u.CPF = mg.cpfUsuario "
             "GROUP BY u.CPF, u.nome "
             "ORDER BY qtd_grupos DESC, u.nome ASC;");
             //select do cpf, nome, e qtd_gp agrupando por CPF e nome (decresc)

    if (mysql_query(conn, query) == 0)
    {
        MYSQL_RES *res = mysql_store_result(conn);
        MYSQL_ROW lin = mysql_fetch_row(res);
        printf("\n--- 6. USUARIOS EM MAIS GRUPOS ---\n");
        while (lin != NULL)
        {
            printf("CPF: %s | %s | Grupos: %s\n", lin[0], lin[1], lin[2]);
            lin = mysql_fetch_row(res);
        }
        mysql_free_result(res);
    }
}

//6.7 - Usuário ha mais tempo sem enviar mensagens
void tempoSemEnv(MYSQL *conn)
{
    char query[512];
    snprintf(query, sizeof(query),
             "SELECT u.CPF, u.nome, MAX(m.dataEnvio) AS ultimo_envio "
             "FROM Usuario u "
             "LEFT JOIN Mensagem m ON u.CPF = m.cpfRemetente "
             "GROUP BY u.CPF, u.nome "
             "ORDER BY ultimo_envio ASC, u.nome ASC "
             "LIMIT 1;");

    if (mysql_query(conn, query) == 0)
    {
        MYSQL_RES *res = mysql_store_result(conn);
        MYSQL_ROW lin = mysql_fetch_row(res);
        printf("\n--- 7. USUARIO HA MAIS TEMPO SEM ENVIAR MENSAGENS ---\n");
        if (lin != NULL)//se consulta der diferente de vazia
        {   //se ultimo_env != NULL
            if(lin[2] != NULL){
                printf("CPF: %s | Nome: %s | Ultimo envio: %s\n", lin[0], lin[1], lin[2]);
            }else{
                printf("CPF: %s | Nome: %s | Ultimo envio: NUNCA ENVIOU\n", lin[0], lin[1]);
            }
        }
        mysql_free_result(res);
    }
}

//6.8 - Mensagens enviadas/recebidas por um usuário em um período
void mensagensPeriodo(MYSQL *conn)
{
    char cpf_alvo[12], dt_ini[15], dt_fim[15];
    char cpf_esc[25], dt_ini_esc[35], dt_fim_esc[35];
    char query[512];
    int enviadas = 0;
    int rec_priv = 0;
    int rec_grp = 0;

    ler_texto("CPF do usuario (11 digitos): ", cpf_alvo, sizeof(cpf_alvo));
    if (strlen(cpf_alvo) != 11){
        printf("Erro: o CPF deve conter 11 digitos.\n");
        return;
    }
    ler_texto("Data inicial (YYYY-MM-DD): ", dt_ini, sizeof(dt_ini));
    ler_texto("Data final   (YYYY-MM-DD): ", dt_fim, sizeof(dt_fim));

    escapar_texto(conn, cpf_alvo, cpf_esc);
    escapar_texto(conn, dt_ini, dt_ini_esc);
    escapar_texto(conn, dt_fim, dt_fim_esc);

    // 1. Mensagens enviadas pelo usuário no período
    snprintf(query, sizeof(query),
             "SELECT COUNT(*) FROM Mensagem "
             "WHERE cpfRemetente = '%s' AND dataEnvio BETWEEN '%s 00:00:00' AND '%s 23:59:59';",
             cpf_esc, dt_ini_esc, dt_fim_esc);

    if (mysql_query(conn, query) == 0)
    {
        MYSQL_RES *r1 = mysql_store_result(conn);
        MYSQL_ROW l1 = mysql_fetch_row(r1);
        if (l1 != NULL && l1[0] != NULL)//se a consulta não for vazia e count não for nulo
            enviadas = atoi(l1[0]);//transforma em int
        mysql_free_result(r1);
    }

    // 2. Mensagens privadas recebidas pelo usuário no período
    snprintf(query, sizeof(query),
             "SELECT COUNT(*) FROM mensagemUsuario mu "
             "JOIN Mensagem m ON mu.idMensagem = m.idMensagem "
             "WHERE mu.cpfDestinatario = '%s' AND m.dataEnvio BETWEEN '%s 00:00:00' AND '%s 23:59:59';",
             cpf_esc, dt_ini_esc, dt_fim_esc);

    if (mysql_query(conn, query) == 0)
    {
        MYSQL_RES *r2 = mysql_store_result(conn);
        MYSQL_ROW l2 = mysql_fetch_row(r2);
        if (l2 != NULL && l2[0] != NULL)
            rec_priv = atoi(l2[0]); //guarda directs recebidas
        mysql_free_result(r2);
    }

    // 3. Mensagens de grupos recebidas pelo usuário no período
    snprintf(query, sizeof(query),
             "SELECT COUNT(*) FROM mensagemGrupo mg "
             "JOIN membroGrupo mb ON mg.idGrupo = mb.idGrupo "
             "JOIN Mensagem m ON mg.idMensagem = m.idMensagem "
             "WHERE mb.cpfUsuario = '%s' AND m.cpfRemetente <> '%s' "
             "  AND m.dataEnvio BETWEEN '%s 00:00:00' AND '%s 23:59:59';",
             cpf_esc, cpf_esc, dt_ini_esc, dt_fim_esc);

    if (mysql_query(conn, query) == 0)
    {
        MYSQL_RES *r3 = mysql_store_result(conn);
        MYSQL_ROW l3 = mysql_fetch_row(r3); //pega a linha do count
        if (l3 != NULL && l3[0] != NULL)
            rec_grp = atoi(l3[0]);//mensagems de grupo recebebidas
        mysql_free_result(r3);
    }

    printf("\n--- 8. MOVIMENTACAO DE %s ATE %s ---\n", dt_ini, dt_fim);
    printf("Mensagens ENVIADAS:  %d\n", enviadas);
    printf("Mensagens RECEBIDAS: %d (Privadas: %d | Grupos: %d)\n",
           rec_priv + rec_grp, rec_priv, rec_grp);
}

// Menu principal dos relatórios (chama cada função separada)

//6.9
void menu_relatorios(MYSQL *conn){
    int op = -1;

    while (op != 0)
    {
        printf("\n=== RELATORIOS ANALITICOS ===\n");
        printf("1 - Percentual de mensagens que cada usuario recebe\n");
        printf("2 - Usuarios com mais amigos\n");
        printf("3 - Quantidade de usuarios em cada grupo\n");
        printf("4 - Usuarios com mais de 3 denuncias\n");
        printf("5 - Motivos mais comuns das denuncias\n");
        printf("6 - Usuarios em mais grupos (ordenado por qtd e nome)\n");
        printf("7 - Usuario ha mais tempo sem enviar mensagens\n");
        printf("8 - Mensagens enviadas/recebidas por usuario em um periodo\n");
        printf("0 - Voltar\n");
        op = ler_inteiro("Escolha o relatorio: ");

        if (op == 1)
            percentual_msgs(conn);
        else if (op == 2)
            usuariosMaisAmigos(conn);
        else if (op == 3)
            usuariosGrupo(conn);
        else if (op == 4)
            usuariosMaisDenunciados(conn);
        else if (op == 5)
            motivosDenuncias(conn);
        else if (op == 6)
            qtd_usuariosGrupos(conn);
        else if (op == 7)
            tempoSemEnv(conn);
        else if (op == 8)
            mensagensPeriodo(conn);
        else if (op != 0)
            printf("Opcao invalida.\n");
    }
}
//7
void painel_administrador(MYSQL *conn, Usuario *usuario)
{
    if (!usuario->ehAdmin) // dupla verificacao se eh admin
    {
        printf("Acesso restrito a administradores.\n");
        return;
    }

    int op = -1;
    char query[512];

    while (op != 0)
    {
        printf("\n=== PAINEL DO ADMINISTRADOR ===\n");
        printf("1 - Desativar / Reativar conta de usuario \n");
        printf("2 - Desativar / Reativar grupo \n");
        printf("3 - Promover usuario a Administrador por CPF \n");
        printf("4 - Relatórios \n");
        printf("0 - Voltar\n");
        op = ler_inteiro("Escolha: ");

        if (op == 1)//desativar/ reativar a conta de usuário
        {
            char cpf_alvo[12];// espaço extra '/0'
            ler_texto("CPF do usuario: ", cpf_alvo, sizeof(cpf_alvo));
            //usa a função ler texto para não ter buffer overflow

            if (strcmp(cpf_alvo, usuario->cpf) == 0) // nao pode desativar a si mesmo -> strcmp = 0 => identicos
            {
                printf("Voce nao pode desativar sua propria conta de administrador.\n");
                continue;
            }

            snprintf(query, sizeof(query),
                     "SELECT nome, ativo FROM Usuario WHERE CPF = '%s';",
                     cpf_alvo); // busca nome e status atual da conta
            if (mysql_query(conn, query) != 0)//deu erro, volta para o inicio do painel de adm 
                continue;

            MYSQL_RES *res = mysql_store_result(conn);//ram
            MYSQL_ROW row = mysql_fetch_row(res); // pega a linha do usuario
            if (row == NULL) //linha vazia -> CPF nao existe
            {
                printf("Usuario nao encontrado.\n");
                mysql_free_result(res);
                continue;
            }
            //se chegou até aqui então tem um resultado com o nome e status

            int ativo = atoi(row[1]); // guarda status atual (1 = ativo, 0 = desativado)
            if (ativo)//transforma em int
                printf("Usuario: %s | Status atual: Ativo\n", row[0]);
            else
                printf("Usuario: %s | Status atual: Desativado\n", row[0]);
            mysql_free_result(res);

            int acao; //ativado -> opção desativar
            if (ativo)
                acao = ler_inteiro("Confirmar DESATIVACAO? (1 = Sim | 0 = Nao): ");
            else //desativado -> opção reativar
                acao = ler_inteiro("Confirmar REATIVACAO? (1 = Sim | 0 = Nao): ");

            if (acao == 1) //desativou ou reativou -> agora para diferenciar ve se tá ativo
            {
                if (ativo) //ativado -> update where cpf = 'x' set ativo = false
                {
                    snprintf(query, sizeof(query),
                             "UPDATE Usuario SET ativo = FALSE WHERE CPF = '%s';", cpf_alvo);
                    if (executar_comando(conn, query))
                        printf("Conta desativada com sucesso!\n"); 
                        //função auxiliar com o valor trocado do sql para entrar direto no if
                }
                else //usuário desativado -> update set ativo = true where cpf  = 'x'
                {   
                    snprintf(query, sizeof(query),
                             "UPDATE Usuario SET ativo = TRUE WHERE CPF = '%s';", cpf_alvo);
                    if (executar_comando(conn, query))
                        printf("Conta reativada com sucesso!\n");
                }
            }
        }
        else if (op == 2) //desativar ou reativar grupo
        {
            int idGrupo = ler_inteiro("ID do grupo: "); //usa o id do auto_increment pra isso
            snprintf(query, sizeof(query),
                     "SELECT nome, ativo FROM Grupo WHERE idGrupo = %d;",
                     idGrupo); // busca nome e status do grupo
            if (mysql_query(conn, query) != 0)
                continue; // deu erro volta do inicio while

            MYSQL_RES *res = mysql_store_result(conn); //guarda a consulta do nome do grupo e ativo na RAM
            MYSQL_ROW row = mysql_fetch_row(res);// pega a consulta, e joga para primeira linha (consulta de tupla unica)
            if (row == NULL) // idGrupo nao existe
            {
                printf("Grupo nao encontrado.\n");
                mysql_free_result(res);
                continue;
            }

            int ativo = atoi(row[1]);//transforma o ativo em int e guarda numa variável local ativo
            if (ativo) // aqui printa o status do grupo
                printf("Grupo: %s | Status atual: Ativo\n", row[0]);
            else
                printf("Grupo: %s | Status atual: Desativado\n", row[0]);
            mysql_free_result(res);

            int acao;
            if (ativo) //aqui escolhe se desativa/reativa ou não
                acao = ler_inteiro("Confirmar DESATIVACAO do grupo? (1 = Sim | 0 = Nao): ");
            else
                acao = ler_inteiro("Confirmar REATIVACAO do grupo? (1 = Sim | 0 = Nao): ");

            if (acao == 1) // alterna ativo-> FALSE ou TRUE
            {       
                if (ativo) //se escolheu 1 e grupo ativo set ativo = false
                {
                    snprintf(query, sizeof(query),
                             "UPDATE Grupo SET ativo = FALSE WHERE idGrupo = %d;", idGrupo);
                    if (executar_comando(conn, query))
                        printf("Grupo desativado com sucesso!\n");
                }
                else //escolheu 1 e não cai no if do ativo -> set ativo = true
                {
                    snprintf(query, sizeof(query),
                             "UPDATE Grupo SET ativo = TRUE WHERE idGrupo = %d;", idGrupo);
                    if (executar_comando(conn, query))
                    //comando deu 0 em executar comando e 1 no como saida da função
                        printf("Grupo reativado com sucesso!\n");
                }
            }
        }
        else if (op == 3) //promover o usuário a adm
        {
            char cpf_novo_admin[12];//cpf já com o '/0'
            ler_texto("CPF do usuario a promover (11 digitos): ", cpf_novo_admin, sizeof(cpf_novo_admin));

            if (strlen(cpf_novo_admin) != 11)// valida tamanho do CPF
            { 
                printf("Erro: o CPF deve conter 11 digitos.\n");
                continue; // volta p inicio do while
            }

            snprintf(query, sizeof(query),
                     "SELECT nome, ehAdmin, ativo FROM Usuario WHERE CPF = '%s';",
                     cpf_novo_admin);
                     //nome, se é admin e tá ativo
            if (mysql_query(conn, query) != 0)
                continue;//erro volta pro while

            MYSQL_RES *res = mysql_store_result(conn);//ram
            MYSQL_ROW row = mysql_fetch_row(res);//pega a primeira linha da consulta
            if (row == NULL) // CPF nao encontrado
            {
                printf("Usuario nao encontrado.\n");
                mysql_free_result(res);
                continue;
            }

            char nome_alvo[101];
            strcpy(nome_alvo, row[0]); 
            int ja_admin = atoi(row[1]);
            int ativo = atoi(row[2]);
            //guarda o nome, ehAdmin e ativo da consulta antes de liberar o resultado
            mysql_free_result(res);

            if (!ativo) // conta desativada nao pode virar admin
            {
                printf("Erro: nao e possivel promover uma conta desativada.\n");
                continue;
            }
            if (ja_admin) // verifica se ja eh admin -> não precisa executar mais nada (redundante)
            {
                printf("O usuario %s ja possui privilegios de administrador.\n", nome_alvo);
                continue;
            }
            //se ele é ativo, e não é admin (passou os IF's) -> apto a ser promovido

            printf("Confirmar promocao de %s (CPF: %s) para Administrador?\n", nome_alvo, cpf_novo_admin);
            int conf = ler_inteiro("1 = Sim | 0 = Nao: ");
            if (conf == 1)
            {//update ehAdmin set true
                snprintf(query, sizeof(query),
                         "UPDATE Usuario SET ehAdmin = TRUE WHERE CPF = '%s';",
                         cpf_novo_admin);
                if (executar_comando(conn, query))
                { //if com função de valor de saída invertido
                    printf("Usuario %s promovido a Administrador com sucesso!\n", nome_alvo);
                }
            }
        }
        else if (op == 4) //menu de relatórios
        {
            menu_relatorios(conn);
        }
        else if (op != 0)
        {
            printf("Opcao invalida.\n");
        }
    }
}

// MENSAGENS DIRETAS, EM GRUPO, BROADCAST, EDIÇÃO E EXCLUSÃO

// 8.1
void enviar_mensagem_direta(MYSQL *conn, Usuario *usuario)
{
    char email_dest[101], cpf_dest[12], nome_dest[101];
    char conteudo[501], conteudo_esc[1002], query[1536];
    //o mais perigoso de ter querys escondidas é o conteudo

    printf("\n--- NOVA MENSAGEM DIRETA ---\n");
    ler_texto("E-mail do destinatario (pode ser o seu proprio): ", email_dest, sizeof(email_dest));

    // converte o email digitado para cpf_dest e verifica se ta ativo
    if (!buscar_usuario_ativo_por_email(conn, email_dest, cpf_dest, nome_dest)){
        printf("Usuario destinatario inexistente ou desativado.\n");
        return;//se não tiver ativo ele logo retorna pro menu de mensagens
    }

    ler_texto("Mensagem (max 500 caracteres): ", conteudo, sizeof(conteudo));
    if (strlen(conteudo) == 0) // nao deixa mandar texto vazio
    {
        printf("A mensagem nao pode ser vazia.\n");
        return;
    }

    escapar_texto(conn, conteudo, conteudo_esc);//escapa a mensagem -> mais perigoso de sql injetction

    // 1. Grava a mensagem na tabela pai Mensagem
    snprintf(query, sizeof(query),
             "INSERT INTO Mensagem (conteudo, cpfRemetente) VALUES ('%s', '%s');",
             conteudo_esc, usuario->cpf);

             //primeiro grava a mensagem com conteudo e quem mandou na tabela pai (Mensagem)
    if (!executar_comando(conn, query))
        return;//der erro na query vai voltar

    int idMensagem = (int)mysql_insert_id(conn);// pega o id gerado pelo auto_increment

    // 2. Vincula ao destinatário na tabela associativa mensagemUsuario
    snprintf(query, sizeof(query),
             "INSERT INTO mensagemUsuario (idMensagem, cpfDestinatario) VALUES (%d, '%s');",
             idMensagem, cpf_dest);
    //pega o id gerado pelo auto_increment para inserir a mensagem na tabela filha
    //junto com o cpf do destinatário (mesmo se for o proprio cpf)

    if (executar_comando(conn, query))
    {   //compara se o cpf do usuario (seu CPF) = cpfDestinatário
        if (strcmp(cpf_dest, usuario->cpf) == 0) // enviou para o proprio email
            printf("Mensagem salva para voce mesmo! (ID: %d)\n", idMensagem);
        else
        //enviou para outra pessoa sem ser você mesmo 
            printf("Mensagem enviada para %s! (ID: %d)\n", nome_dest, idMensagem);
    }
}

//8.2
void enviar_mensagem_grupos(MYSQL *conn, Usuario *usuario)
{
    char conteudo[501], conteudo_esc[1002], query[1536];

    printf("\n--- ENVIAR MENSAGEM PARA GRUPO(S) ---\n");
    snprintf(query, sizeof(query),
             "SELECT g.idGrupo, g.nome FROM membroGrupo mg "
             "JOIN Grupo g ON mg.idGrupo = g.idGrupo "
             "WHERE mg.cpfUsuario = '%s' AND g.ativo = TRUE ORDER BY g.idGrupo;",
             usuario->cpf); // lista os grupos ativos que o usuario participa
            //join Grupo, membroGrupo, Usuario -> g.nome e g.idGrupo ou mg.idGrupo

    if (mysql_query(conn, query) == 0)//sucesso
    {
        MYSQL_RES *res = mysql_store_result(conn);
        MYSQL_ROW row;//armazena a consulta nesta variavel
        if (mysql_num_rows(res) == 0) // nao participa de nenhum grupo ativo
        {
            printf("Voce nao participa de nenhum grupo ativo.\n");
            mysql_free_result(res);
            return;
        }
        printf("Seus grupos ativos:\n");
        while ((row = mysql_fetch_row(res)) != NULL) // mostra id e nome dos grupos
        //pega a linha e passa para proxima -> começa da linha 0 ou -1, e a partir de fetch_row passa a tupla
        {
            printf("  [%s] %s\n", row[0], row[1]); //[idGrupo] nomeGrupo
        }
        mysql_free_result(res);
    }

    ler_texto("\nConteudo da mensagem (max 500 caracteres): ", conteudo, sizeof(conteudo));
    if (strlen(conteudo) == 0) // bloqueia mensagem vazia
    {
        printf("A mensagem nao pode ser vazia.\n");
        return;
    }

    escapar_texto(conn, conteudo, conteudo_esc);//escapa a mensagem

    // insere a mensagem uma unica vez na tabela Mensagem
    snprintf(query, sizeof(query),
             "INSERT INTO Mensagem (conteudo, cpfRemetente) VALUES ('%s', '%s');",
             conteudo_esc, usuario->cpf);
    if (!executar_comando(conn, query))//se der erro volta para o menu de mensagem
        return;

    int idMensagem = (int)mysql_insert_id(conn); // guarda o id da mensagem criada
    int enviados = 0; // contador de grupos que receberam
    int continuar = 1; //mantem dentro do loop até digitar "fim"

    while (continuar == 1) // loop para publicar em 1 ou varios grupos
    {
        int idGrupo = ler_inteiro("ID do grupo: ");//apos digitar a mensagem e inserir ela na tabela pai (Mensagem)

        if (usuario_pertence_grupo_ativo(conn, usuario->cpf, idGrupo) == 0) // verifica se ta no grupo e se ta ativo
        {//retorna 1 se pertencer
            printf("Voce nao pertence ao grupo %d ou ele esta desativado.\n", idGrupo);
        }
        else
        {//aqui a gente usa o ignore, pq se inserir denovo no mesmo grupo ele vai dizer que inseriu e segue a vida
            snprintf(query, sizeof(query),
                     "INSERT IGNORE INTO mensagemGrupo (idMensagem, idGrupo) VALUES (%d, %d);",
                     idMensagem, idGrupo); // ignora se o usuario repetir o mesmo idGrupo no loop

            if (executar_comando(conn, query) && mysql_affected_rows(conn) > 0) //alguma tupla alterada/ inserida
            {//alterou tupla então a mensagem é nova naquele grupo
                printf("Publicada no grupo %d!\n", idGrupo);
                enviados++;
            }
            else
            {//alterou nada -> mensagem já tinha sido inserida na tabela mensagemGrupo com aquele id
                printf("Este grupo ja recebeu esta mensagem.\n");
            }
        }

        continuar = ler_inteiro("Publicar em outro grupo? (1 = Sim / 0 = Nao): ");
        //se continuar zerar quebra o while
    }
    //como o conteudo é escrevido antes, e tem que inserir na tabela pai antes da tabela filho, 
    //tem chance de criar uma mensagem que não vai ser destinada a ninguém -> mensagem sem destino
    if (enviados == 0) // se nenhum grupo valido foi escolhido apaga a mensagem "pai"
    {
        snprintf(query, sizeof(query), "DELETE FROM Mensagem WHERE idMensagem = %d;", idMensagem);
        executar_comando(conn, query);
        printf("Envio cancelado: nenhum grupo valido selecionado.\n");
    }
    else
    {
        printf("Mensagem [%d] publicada em %d grupo(s)!\n", idMensagem, enviados);//numero de grupos enviados
    }
}

//8.3
void visualizar_mensagens(MYSQL *conn, Usuario *usuario)
{
    char query[1024];

    printf("\n=== MENSAGENS PRIVADAS (RECEBIDAS / ENVIADAS) ===\n");
    snprintf(query, sizeof(query),
             "SELECT m.idMensagem, uRem.nome, uDest.nome, m.dataEnvio, m.dataEdicao, m.conteudo "
             "FROM mensagemUsuario mu "
             "JOIN Mensagem m ON mu.idMensagem = m.idMensagem "
             "JOIN Usuario uRem ON m.cpfRemetente = uRem.CPF "
             "JOIN Usuario uDest ON mu.cpfDestinatario = uDest.CPF "
             "WHERE (mu.cpfDestinatario = '%s' AND mu.excluidoDestinatario = FALSE) "
             "   OR (m.cpfRemetente = '%s' AND mu.excluidoRemetente = FALSE) "
             "ORDER BY m.dataEnvio ASC;",
             usuario->cpf, usuario->cpf);

            //pega o id da mensagem, usuario que enviou, usuario que recebeu
            //data de envio, data de edição e conteudo
            //faz join de Usuario como destino e remetente, Mensagem, MensagemUsuario
            //pega as mensagem onde o usuario é o destinatario e não foi excluido 
            //pega as mensagens onde o usuario enviou e ele não excluiu

    if (mysql_query(conn, query) == 0)//deu certo a query no mysql
    {
        MYSQL_RES *res = mysql_store_result(conn);
        MYSQL_ROW row;
        if (mysql_num_rows(res) == 0)//numero de linhas  = 0 -> consulta vazia -> sem mensagens enviadas ou recebidas usuario
        {
            printf("Nenhuma mensagem privada na sua caixa.\n");
        }
        else
        {
            while ((row = mysql_fetch_row(res)) != NULL)
            {
                if (row[4] != NULL) // se dataEdicao nao for NULL mostra quando foi editada também
                {
                    printf("[ID %s] De: %s -> Para: %s | Em: %s (Editada em: %s)\n   \"%s\"\n",
                           row[0], row[1], row[2], row[3], row[4], row[5]);
                           //id mensagem de remetente para destinatário em dataEnvio editada em dataEdição
                }
                else
                {
                    printf("[ID %s] De: %s -> Para: %s | Em: %s\n   \"%s\"\n",
                           row[0], row[1], row[2], row[3], row[5]);
                    //dataEdicao == NULL -> idMensagem, de Remetente para Destinatário em dataEnvio
                }
            }
        }
        mysql_free_result(res); // libera resultado consulta da ram
    }

    printf("\n=== MENSAGENS DOS MEUS GRUPOS ===\n");
    snprintf(query, sizeof(query),
             "SELECT g.idGrupo, g.nome, m.idMensagem, uRem.nome, m.dataEnvio, m.dataEdicao, m.conteudo "
             "FROM mensagemGrupo mg "
             "JOIN membroGrupo mb ON mg.idGrupo = mb.idGrupo "
             "JOIN Grupo g ON mg.idGrupo = g.idGrupo "
             "JOIN Mensagem m ON mg.idMensagem = m.idMensagem "
             "JOIN Usuario uRem ON m.cpfRemetente = uRem.CPF "
             "WHERE mb.cpfUsuario = '%s' AND g.ativo = TRUE AND mg.excluido = FALSE "
             "ORDER BY m.dataEnvio ASC;",
             usuario->cpf);
            //pega idGrupo, nomeGrupo, idMensagem, nomeRemente, dataEnvio, dataEdicao, conteudo
            //grupo precisa estar ativo
            //mensagemGrupo não pode estar excluida (se não aparece pra ninguem)
            //mensagemGrupo join Mensagem join membroGrupo join Grupo join Usuario

            //outras palavras, lê todas as mensagens 
            //enviadas e recebidas em mensageGrupo ou mensagemUsuario com 
            //remetente ou destinatário = seuCPF
                
    if (mysql_query(conn, query) == 0)
    {
        MYSQL_RES *res = mysql_store_result(conn);
        MYSQL_ROW row;
        if (mysql_num_rows(res) == 0)
        {
            printf("Nenhuma mensagem de grupo encontrada.\n");
        }
        else
        {
            while ((row = mysql_fetch_row(res)) != NULL) 
            //se a tabela não tiver vazia entra nesse loop, a cada fetch_row ele passa pra proxima tupla
            //tupla == NULL -> cabou as tuplas resultantes
            {
                if (row[5] != NULL) // verifica se foi editada a cada linha 
                {
                    printf("[Grupo %s - %s | Msg ID %s] De: %s enviada em: %s (Editada em: %s):\n   \"%s\"\n",
                           row[0], row[1], row[2], row[3], row[4], row[5], row[6]);
                }       //grupo idGrupo - nomeGrupo | idMensagem | nomeRemetente em dataEnvio | editada em: dataEdição
                        // \n conteudo 
                else
                {
                    printf("[Grupo %s - %s | Msg ID %s] %s em %s:\n   \"%s\"\n",
                           row[0], row[1], row[2], row[3], row[4], row[6]);
                }
            }
        }
        mysql_free_result(res);
    }
}

//8.4
// Editar conteúdo de mensagem própria (Trigger grava dataEdicao automaticamente)
void editar_mensagem(MYSQL *conn, Usuario *usuario)
{
    int idMensagem = ler_inteiro("\nInforme o ID da mensagem que deseja editar: ");
    char novo_conteudo[501], esc[1002], query[1536];

    ler_texto("Novo conteudo: ", novo_conteudo, sizeof(novo_conteudo));
    if (strlen(novo_conteudo) == 0) 
    // nao permite gerar uma edição de conteudo vazioa
    {
        printf("O conteudo nao pode ser vazio.\n");
        return;
    }

    escapar_texto(conn, novo_conteudo, esc);
    snprintf(query, sizeof(query),
             "UPDATE Mensagem SET conteudo = '%s' "
             "WHERE idMensagem = %d AND cpfRemetente = '%s';",
             esc, idMensagem, usuario->cpf);
    // o trigger no MySQL preenche dataEdicao sozinho (current_timestamp)

    if (executar_comando(conn, query))
    {
        if (mysql_affected_rows(conn) > 0) // verifica se alguma linha foi alterada de fato
            printf("Mensagem atualizada! Data de edicao registrada automaticamente.\n");
            //alterou alguma linha? -> você é remetente e digitou o id certo
        else
            printf("Mensagem nao encontrada ou voce nao e o remetente dela.\n");
    }
}

//8.5
// Excluir mensagem unilateral (Trigger apaga definitivamente se ambos excluírem)
void excluir_mensagem(MYSQL *conn, Usuario *usuario)
{
    int idMensagem = ler_inteiro("\nInforme o ID da mensagem que deseja excluir da sua caixa: ");
    char query[512];
    int apagou_algo = 0;

    //GRUPO A: mensagens Privadas
    // Caso 1: auto Mensagem e se sou apenas quem recebeu a mensagem
    //faz com que o trigger funcione para deleção de auto Mensagens
    snprintf(query, sizeof(query),
             "UPDATE mensagemUsuario SET excluidoDestinatario = TRUE "
             "WHERE idMensagem = %d AND cpfDestinatario = '%s' AND excluidoDestinatario = FALSE;",
             idMensagem, usuario->cpf);
    if (executar_comando(conn, query) && mysql_affected_rows(conn) > 0)
    {
        apagou_algo = 1; //comando foi executado e alterou alguma linha 
    }

    // Verifica se quem tá apagando é remetente ou destinatário
    //mesmo já tendo apagado para o destinatário caso seja
    int sou_remetente = 0;
    snprintf(query, sizeof(query),
             "SELECT 1 FROM Mensagem WHERE idMensagem = %d AND cpfRemetente = '%s';",
             idMensagem, usuario->cpf);
             //select 1 usado apenas para verificar existência
             //se a mensagem não for da pessoa a consulta será vazia
    if (mysql_query(conn, query) == 0)
    {
        MYSQL_RES *res = mysql_store_result(conn); // guarda consulta na RAM
        if (res != NULL && mysql_num_rows(res) > 0)//consulta não vazia
        {
            sou_remetente = 1; // confirma que o usuário é dono da mensagem
        }
        if (res != NULL) //se a tabela não for vazia (ou seja, retornar 1)
            mysql_free_result(res);//libera o resultado da ram
    }

    if (sou_remetente)
    {
        // Marca excluidoRemetente direto em mensagemUsuario (sem JOIN com Mensagem para nao travar o trigger)
        snprintf(query, sizeof(query),
                 "UPDATE mensagemUsuario SET excluidoRemetente = TRUE "
                 "WHERE idMensagem = %d AND excluidoRemetente = FALSE;",
                 idMensagem);
                 //se sou remetente aí faz: set excluidoRemetente = TRUE
        if (executar_comando(conn, query) && mysql_affected_rows(conn) > 0)
        {
            apagou_algo = 1;
        }

        //bloco B: mensagemGrupo
        // Se nao era privada, tenta marcar como excluida em mensagemGrupo
        if (!apagou_algo)
        {
            snprintf(query, sizeof(query),
                     "UPDATE mensagemGrupo SET excluido = TRUE "
                     "WHERE idMensagem = %d AND excluido = FALSE;",
                     idMensagem);
            if (executar_comando(conn, query) && mysql_affected_rows(conn) > 0)
            {
                apagou_algo = 1; //comando deu certo e alterou alguma linha
            }
        }
    }

    if (apagou_algo)
        printf("Mensagem removida da sua caixa de mensagens!\n");
    else
        printf("Mensagem nao encontrada na sua caixa ou ja excluida.\n");
}
//8.6
void menu_mensagens(MYSQL *conn, Usuario *usuario)
{
    int op = -1;
    while (op != 0)
    {
        printf("\n=== MENSAGENS ===\n");
        printf("1 - Enviar mensagem direta por e-mail\n");
        printf("2 - Enviar mensagem para grupo(s)\n");
        printf("3 - Ler minhas mensagens (Privadas e Grupos)\n");
        printf("4 - Editar mensagem enviada por mim\n");
        printf("5 - Excluir mensagem da minha caixa\n");
        printf("0 - Voltar\n");
        op = ler_inteiro("Escolha: ");

        if (op == 1)
            enviar_mensagem_direta(conn, usuario);
        else if (op == 2)
            enviar_mensagem_grupos(conn, usuario);
        else if (op == 3)
            visualizar_mensagens(conn, usuario);
        else if (op == 4)
            editar_mensagem(conn, usuario);
        else if (op == 5)
            excluir_mensagem(conn, usuario);
        else if (op != 0)
            printf("Opcao invalida.\n");
    }
}

// ============================================================================
// FUNÇÃO PRINCIPAL (MENUS)
// ============================================================================

int main(void)
{
    MYSQL *conn = conectar_banco(); // inicializa ponteiro de conexão
    if (conn == NULL)
        return 1; // erro

    Usuario usuario = {"", "", 0, 0};
    int opcao;

    // while 1 é um loop infinito até que alguém escolha 0 em alguma ação (sair, sair do programa (após login))
    while (1)
    {
        if (usuario.logado == 0)
        {
            printf("\n");
            printf("=== SISTEMA DE MENSAGENS ===\n");
            printf("1 - Entrar (Login)\n");
            printf("2 - Cadastrar Usuario\n");
            printf("0 - Sair\n");
            opcao = ler_inteiro("Opcao: ");

            while ((opcao > 2) || (opcao < 0))
            {
                opcao = ler_inteiro("Opção invalida, digite novamente: ");
            }

            if (opcao == 1)
            {
                fazer_login(conn, &usuario);
                int opcaoLogin;
                while (usuario.logado != 1)
                {
                    printf("\n");
                    opcaoLogin = ler_inteiro("1 - Tentar Novamente | 0 - voltar a tela incial: ");
                    if (opcaoLogin == 1)
                    {
                        fazer_login(conn, &usuario);
                    }
                    else if (opcaoLogin == 0)
                    {
                        break;
                    }
                    else
                    {
                        printf("\n");
                        printf("entrada incorreta, digite novamente\n");
                    }
                }
            }
            else if (opcao == 2)
            { // cadastrar
                cadastrar_usuario(conn);
            }
            else if (opcao == 0)
            { // sair
                printf("\ntchau!");
                break;
            }
            else
                printf("Opcao invalida.\n");
        }
        else
        { // se estiver logado entra aqui (se não estiver logado -> faz o login e itera o loop)

            printf("\n=== MENU PRINCIPAL - (%s) ===\n", usuario.nome);
            printf("1 - Meus Dados Cadastrais (Ver / Editar)\n");
            printf("2 - Amizades (Listar / Adicionar / Remover)\n");
            printf("3 - Grupos (Listar / Criar / Gerenciar / Denunciar)\n");
            printf("4 - Mensagens (Privadas / Grupos / Editar / Excluir)\n");
            if (usuario.ehAdmin)
            {
                printf("5 - [ADMIN] Painel Administrativo\n");
            }
            printf("9 - Deslogar (Logout)\n");
            printf("0 - Sair do Programa\n");
            opcao = ler_inteiro("Opcao: ");

            if (opcao == 1)
                gerenciar_minha_conta(conn, &usuario);
            else if (opcao == 2)
                menu_amizades(conn, &usuario);
            else if (opcao == 3)
                menu_grupos(conn, &usuario);
            else if (opcao == 4)
                menu_mensagens(conn, &usuario);
            else if (opcao == 5 && usuario.ehAdmin)
                painel_administrador(conn, &usuario);
            else if (opcao == 9)
                usuario.logado = 0;
            else if (opcao == 0)
            {
                printf("tchau!\n");
                break;
            }
            else
                printf("Opcao invalida.\n");
        }
    }

    mysql_close(conn);
    return 0;
}