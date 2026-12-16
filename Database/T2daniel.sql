drop database if exists sistemaMensagens;
create database sistemaMensagens;

use sistemaMensagens;

-- Usuario
create table Usuario (
   CPF char(11) not null primary key,
   nome varchar(100) not null,
   email varchar(100) not null unique, 
   senha varchar(64) not null,
   dataCadastro datetime not null default current_timestamp,
   ehAdmin boolean not null default false,
   ativo boolean not null default true
);

-- administrador semente (inicial - administrador raiz sistema + usuário)
insert into Usuario (CPF, nome, email,senha,ehAdmin) values ('00000000000', 'Adm', 'admin@gmail.com','102030',TRUE);
insert into Usuario (CPF, nome, email,senha,ehAdmin) values ('00011122233', 'Daniel', 'daniel@email.com','102030',TRUE);

-- Rel: Amizade (autoRelacionamento N:M)
create table Amizade (
   cpfUsuario1 char(11) not null,
   cpfUsuario2 char(11) not null,
   primary key(cpfUsuario1, cpfUsuario2),
   constraint check_cpf_dif check (cpfUsuario1 <> cpfUsuario2),
   constraint ch_estrangeira_amizade1 foreign key (cpfUsuario1) references Usuario(CPF) on delete cascade ,
   constraint ch_estrangeira_amizade2 foreign key (cpfUsuario2) references Usuario(CPF) on delete cascade 
); 

-- Grupo
create table Grupo (
   idGrupo int auto_increment,
   nome varchar(100) not null,
   ativo boolean not null default true,
   cpfCriador char(11) not null,
   primary key(idGrupo),
   constraint ch_estrangeira_cpfCriador foreign key (cpfCriador) references Usuario(CPF) 
);

-- FK Rel: Cria (Usuario - Grupo)

-- Rel: membroGrupo N:M (Usuario - Grupo)
create table membroGrupo (
   idGrupo int not null,
   cpfUsuario char(11) not null,
   primary key (idGrupo,cpfUsuario),
   constraint ch_estrangeira_mGrupo foreign key (idGrupo) references Grupo(idGrupo) on delete cascade ,
   constraint ch_estrangeira_mUsuario foreign key (cpfUsuario) references Usuario(CPF) on delete cascade 
);

-- Mensagem
create table Mensagem (
   idMensagem int auto_increment,
   conteudo varchar(500) not null,
   dataEnvio datetime not null default current_timestamp,
   dataEdicao datetime null default null,
   cpfRemetente char(11) not null,
   primary key (idMensagem),
   constraint ch_estrangeira_msgRemetente foreign key (cpfRemetente) references Usuario(CPF)
);
-- FK Rek: Envia (Usuario - Mensagem)

-- Rel: MensagemUsuario N:M (Mensagem - Usuario)
create table mensagemUsuario (
   idMensagem int not null,
   cpfDestinatario char(11) not null,
   excluidoRemetente boolean not null default false,
   excluidoDestinatario boolean not null default false,
   primary key (idMensagem, cpfDestinatario),
   constraint ch_estrangeira_mensagem foreign key (idMensagem) references Mensagem(idMensagem) on delete cascade,
   constraint ch_estrangeira_destinatarioMsg foreign key (cpfDestinatario) references Usuario(CPF)
);

-- Rel: mensagemGrupo N:M (MensagemGrupo)
create table mensagemGrupo (
   idMensagem int not null,
   idGrupo int not null,
   excluido boolean not null default false,
   primary key (idMensagem, idGrupo),
   constraint ch_estrangeira_mensagemGrupo foreign key (idMensagem) references Mensagem(idMensagem) on delete cascade,
   constraint ch_estrangeira_grupo foreign key (idGrupo) references Grupo(idGrupo) on delete cascade
);

-- Denuncia
create table Denuncia (
   idDenuncia int auto_increment,
   motivo varchar(150) not null,
   dataDenuncia datetime not null default current_timestamp,
   cpfDenunciante char(11) not null,
   cpfDenunciado char(11) not null,
   idGrupo int not null,
   primary key (idDenuncia),
   constraint ch_estrangeira_denunciante foreign key (cpfDenunciante) references Usuario(CPF),
   constraint ch_estrangeira_denunciado foreign key (cpfDenunciado) references Usuario(CPF),
   constraint ch_estrangeira_grupoDenuncia foreign key (idGrupo) references Grupo(idGrupo)
);
/*
FK's: 
fazDenuncia (Usuario - Denuncia)
SofreDenuncia (Usuario - Denuncia)
Ocorre_Em (Grupo - Denuncia)
*/


use sistemaMensagens;
select * from Mensagem;

-- Triggers

delimiter $$
create trigger alterar_data_Mensagem_trigger
before update on Mensagem
for each row
begin 
   if new.conteudo <> old.conteudo then
      set new.dataEdicao = current_timestamp;
   end if;
end $$ 



delimiter $$
create trigger excluir_mensagem_ambos_trigger
after update on mensagemUsuario 
for each row
begin
   if new.excluidoRemetente = true and new.excluidoDestinatario = true then
      delete from Mensagem where idMensagem = new.idMensagem;
   end if; 
end $$

