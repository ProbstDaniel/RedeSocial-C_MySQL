# Sistema de Mensagens e Rede Social em C + MySQL

Aplicação de linha de comando (CLI) desenvolvida em **C** integrada a um banco de dados relacional **MySQL**, implementando funcionalidades de rede social, mensageria direta e em grupos, além de moderação administrativa.

## Funcionalidades
- **Autenticação e Perfil:** Cadastro com validação de CPF e e-mail únicos, login e atualização cadastral.
- **Conexões:** Envio e aceite de solicitações de amizade por e-mail e listagem de contatos ativos.
- **Mensageria:** Envio de mensagens privadas e em grupos, com controle de exclusão via *triggers* no banco de dados.
- **Grupos e Moderação:** Criação de grupos, gestão de membros, sistema de denúncias e painel administrativo para ativação/desativação de contas e emissão de métricas.

## Modelagem do Banco de Dados
O banco (`sistema_mensagens`) foi modelado com as entidades principais `Usuario`, `Grupo`, `Mensagem` e `Denuncia`, além das tabelas associativas `Amizade`, `membroGrupo`, `mensagemUsuario` e `mensagemGrupo`.

![Diagrama Entidade-Relacionamento](docs/der.png)

## Como Executar

### Pré-requisitos
- Compilador GCC
- Servidor MySQL instalado e em execução
- Biblioteca cliente do MySQL para C (`libmysqlclient-dev`)

### Passo a passo
1. **Configure o banco de dados:**
   Execute o script SQL no seu servidor MySQL para criar as tabelas e *triggers*:
   ```bash
   mysql -u root -p < database/schema.sql