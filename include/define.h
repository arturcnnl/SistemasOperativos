#define SERVER "fifo_dserver"   //aqui
#define CLIENT "fifo_dclient"   //aqui

//definir ints para o type
#define ADICIONAR 1       // -a
#define REMOVER 2         // -d
#define LINHAS 3          // -l
#define CONSULTAR 4       // -c
#define LISTAR_IDS 5      // -s
#define FECHAR 6          // -f
#define ID_SIZE 10


//mensagem cliente -> servidor
typedef struct request{
    int pid;
    int type;
    char arguments[512]; 
}Rqst;

//obra
typedef struct obra {
    char id[ID_SIZE+1];               // Identificador único do documento
    char title[201];      // Título do documento (máximo de 200 caracteres + '\0')
    char authors[201];    // Autor(es) do documento (máximo de 200 caracteres + '\0')
    int year;             // Ano do documento
    char path[65];        // Caminho relativo do documento (máximo de 64 caracteres + '\0') 
} Obra;


