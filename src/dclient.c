#include <stdio.h>
#include <stdlib.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <unistd.h>
#include <fcntl.h>
#include "define.h"
#include <string.h>

int main(int argc, char *argv[]){


    if (argc < 2) {
		printf("Missing argument.\n");
		_exit(1);
	}

    //criar fifo cliente
	char fifo_dclient[20];
	sprintf(fifo_dclient, "%s-%d", CLIENT, getpid());

	int res = mkfifo(fifo_dclient, 0640);
	if (res == -1) {
		perror("erro ao criar fifo");
		return -1;
	}

	printf("FIFO do cliente Criado");



    // abrir fifo servidor
    printf("Abrir FIFO servidor para escrever...\n");
	int fifo_dserver = open(SERVER, O_WRONLY);
	if(fifo_dserver == -1){
		perror("Erro ao abrir FIFO servidor");
		return -1;
	}

	// mandar pedidos para o servidor
	if (strcmp(argv[1], "-a") == 0) {
		if (argc < 6) { // Verifica argumentos
			printf("Usage: dclient -a \"title\" \"authors\" \"year\" \"path\"\n");
			return -1;
    	}

		// Validar os tamanhos dos argumentos
		if (strlen(argv[2]) > 200) {
			printf("Erro: O título excede o tamanho máximo de 200 caracteres.\n");
			return -1;
		}
		if (strlen(argv[3]) > 200) {
			printf("Erro: Os autores excedem o tamanho máximo de 200 caracteres.\n");
			return -1;
		}
		if (strlen(argv[5]) > 64) {
			printf("Erro: O caminho excede o tamanho máximo de 64 caracteres.\n");
			return -1;
		}
		
		Rqst req;
		req.pid = getpid();
		req.type = ADICIONAR;
		// Concatenar os argumentos no campo 'arguments'
		snprintf(req.arguments, sizeof(req.arguments), "%s|%s|%s|%s", argv[2], argv[3], argv[4], argv[5]);

		// Enviar o request para o servidor
		res = write(fifo_dserver, &req, sizeof(req));
		if(res == -1){
			perror("erro ao escrever fifo servidor");
			return -1;
		}
		
		printf("Enviei o request de adicionar para o servidor\n");
		close(fifo_dserver);
		


	} else if (strcmp(argv[1], "-d") == 0){	//-d id
		if(argc < 3){
			printf("Usage: dclient -d \"id\"\n");
			return -1;
		}
		
		Rqst req;
		req.pid = getpid();
		req.type = REMOVER;

		strncpy(req.arguments, argv[2], sizeof(req.arguments) -1);
		req.arguments[sizeof(req.arguments) - 1] = '\0';

		res = write(fifo_dserver, &req, sizeof(req));
		if(res==-1){
			perror("erro ao escrever fifo servidor");
			return -1;
		}

		printf("Enviei o request de remover para o servidor\n");
		close(fifo_dserver);
		


	} else if (strcmp(argv[1], "-l") == 0){ // -l id "palavra-chave"
		if(argc < 4){
			printf("Usage: dclient -l \"id\" \"keyword\"\n");
			return -1;
		}
		
		Rqst req;
		req.pid = getpid();
		req.type = LINHAS;

		snprintf(req.arguments, sizeof(req.arguments), "%s|%s", argv[2], argv[3]);

		res = write(fifo_dserver, &req, sizeof(req));
		if(res==-1){
			perror("erro ao escrever fifo servidor");
			return -1;
		}

		printf("Enviei o request de listagem (ID: %s, Palavra-chave: %s) para o servidor\n", argv[2], argv[3]);
		close(fifo_dserver);
		


	} else if (strcmp(argv[1], "-c") == 0){ // -c id
		if(argc < 3){
			printf("Usage: dclient -c \"id\"\n");
			return -1;
		}

		Rqst req;
		req.pid = getpid();
		req.type = CONSULTAR;

		strncpy(req.arguments, argv[2], sizeof(req.arguments) -1);
		req.arguments[sizeof(req.arguments) - 1] = '\0';

		res = write(fifo_dserver, &req, sizeof(req));
		if(res==-1){
			perror("erro ao escrever fifo servidor");
			return -1;
		}

		printf("Enviei o request de consulta para o servidor\n");
		close(fifo_dserver);



	} else if (strcmp(argv[1], "-s") == 0){ // -s "keyword"
		if(argc < 3){
			printf("Usage: dclient -s \"keyword\"\n");
			return -1;
		}
		
		Rqst req;
		req.pid = getpid();
		req.type = LISTAR_IDS;

		strncpy(req.arguments, argv[2], sizeof(req.arguments) -1);
		req.arguments[sizeof(req.arguments) - 1] = '\0';

		res = write(fifo_dserver, &req, sizeof(req));
		if(res==-1){
			perror("erro ao escrever fifo servidor");
			return -1;
		}

		printf("Enviei o request de pesquisa (Keyword: %s) para o servidor\n", argv[2]);
    	close(fifo_dserver); // Fecha o FIFO do servidor



	} else if (strcmp(argv[1], "-f") == 0){
		Rqst req;
		req.pid = getpid();
		req.type = FECHAR;
		req.arguments[0] = '\0'; // Limpa o campo de argumentos

		res = write(fifo_dserver, &req, sizeof(req));
		if(res==-1){
			perror("erro ao escrever fifo servidor");
			return -1;
		}
		printf("Enviei o request de fechar o servidor\n");
		close(fifo_dserver);
		// Fecha o FIFO do servidor

	} else {
		printf("Tipo de pedido inválido.\n");
		return -1;
	}

	Rqst req;

	//abrir fifo do cliente para ler
	printf("Vou abrir o fifo cliente para ler...\n");
	int fifo_dclient_rd = open(fifo_dclient, O_RDONLY);
	if(fifo_dclient_rd == -1) {
		perror("erro");
		return -1;
	}

	printf("sucesso ao abrir fifo \n");

	if (strcmp(argv[1], "-s") == 0) {
		while (1) {
			// Ler resposta do servidor
			if (read(fifo_dclient_rd, &req, sizeof(req)) == -1) {
				perror("erro ao ler do servidor");
				return -1;
			}
			if (strcmp(req.arguments, "end") == 0) {
				break;
			}
			printf("%s\n", req.arguments);
			
		}
	}
	else {
		// Ler resposta do servidor
		if(read(fifo_dclient_rd, &req, sizeof(req))==-1){
			perror("erro ao ler do servidor");
			return -1;
		}
	
		printf("RESPOSTA: %s\n", req.arguments);
	}


	close(fifo_dclient_rd);
	res = unlink(fifo_dclient);
	if (res == -1) {
		perror("erro ao remover fifo cliente");
		return -1;
	}

}