#include <stdio.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#include <fcntl.h>
#include "define.h"
#include <glib.h>
#include <string.h>
#include <stdint.h>

// Função para gerar um ID único com base no caminho do arquivo
void getId(const char *input, char *output)
{
    const char charset[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789";
    size_t charset_len = strlen(charset);
    uint64_t hash = 5381;

    while (*input)
    {
        hash = ((hash << 5) + hash) + (unsigned char)(*input++);
    }

    for (int i = 0; i < ID_SIZE; i++)
    {
        output[i] = charset[hash % charset_len];
        hash /= charset_len;
    }

    output[ID_SIZE] = '\0';
}

// Estrutura do sistema de cache com política LRU
typedef struct
{
    GHashTable *memory_cache;
    GQueue *lru_list;
    int max_entries;
    int current_size;
    char *document_folder;
} Cache;

// Inicializa o sistema de cache
Cache *init_cache(int max_entries, char *document_folder)
{
    Cache *cache = malloc(sizeof(Cache));
    if (!cache)
    {
        perror("Erro ao alocar memória para o cache");
        exit(1);
    }
    cache->memory_cache = g_hash_table_new(g_str_hash, g_str_equal);
    cache->lru_list = g_queue_new();
    cache->max_entries = max_entries;
    cache->current_size = 0;
    cache->document_folder = document_folder;
    return cache;
}

// Lê as obras guardadas em disco e carrega-as para a cache
void load_from_disk(Cache *cache)
{
    int fd = open("documento.txt", O_RDONLY);
    if (fd == -1)
    {
        perror("Erro ao abrir documento.txt");
        return;
    }
    char buffer[4096];
    ssize_t bytes_read;
    char line[1024];
    int line_pos = 0;

    while ((bytes_read = read(fd, buffer, sizeof(buffer))) > 0)
    {
        for (ssize_t i = 0; i < bytes_read; i++)
        {
            if (buffer[i] == '\n' || line_pos >= (int)sizeof(line) - 1)
            {
                line[line_pos] = '\0';
                if (line_pos > 0)
                {
                    Obra *obra = malloc(sizeof(Obra));
                    if (!obra)
                    {
                        perror("Erro ao alocar memória para a obra");
                        close(fd);
                        exit(1);
                    }
                    sscanf(line, "%[^|]|%[^|]|%[^|]|%d|%s", obra->id, obra->title, obra->authors, &obra->year, obra->path);
                    if (cache->current_size < cache->max_entries)
                    {
                        g_hash_table_insert(cache->memory_cache, strdup(obra->id), obra);
                        g_queue_push_tail(cache->lru_list, strdup(obra->id));
                        cache->current_size++;
                    }
                    else
                    {
                        free(obra);
                    }
                }
                line_pos = 0;
            }
            else
            {
                line[line_pos++] = buffer[i];
            }
        }
    }
    
    close(fd);
}

// Adiciona uma obra à cache
void add_to_cache(Cache *cache, Obra *obra)
{
    if (cache->current_size == cache->max_entries)
    {
        char *oldest_id = g_queue_pop_head(cache->lru_list);
        Obra *evicted = (oldest_id) ?g_hash_table_lookup(cache->memory_cache, oldest_id) :NULL;
        if (evicted)
        {
            g_hash_table_remove(cache->memory_cache, oldest_id);
            free(evicted);
            free(oldest_id);
            cache->current_size--;
        }
    }
    g_hash_table_insert(cache->memory_cache, strdup(obra->id), obra);
    g_queue_push_tail(cache->lru_list, strdup(obra->id));
    cache->current_size++;
}

// Procura uma obra na cache e, se não encontrar, procura no disco
Obra *find_in_cache_or_disk(Cache *cache, const char *id)
{
    Obra *obra = g_hash_table_lookup(cache->memory_cache, id);
    if (obra)
    {
        // Atualiza a lista LRU
        g_queue_remove(cache->lru_list, id);
        g_queue_push_tail(cache->lru_list, strdup(id));
        return obra;
    }

    
    int fd = open("documento.txt", O_RDONLY);
    if (fd == -1)
    {
        perror("Erro ao abrir documento.txt para leitura");
        return NULL;
    }
    char buffer[4096];
    char line[1024];
    int line_pos = 0;
    ssize_t bytes_read;
    while ((bytes_read = read(fd, buffer, sizeof(buffer))) > 0)
    {
        for (ssize_t i = 0; i < bytes_read; i++)
        {
            if (buffer[i] == '\n' || line_pos >= (int)sizeof(line) - 1)
            {
                line[line_pos] = '\0';
                if (line_pos > 0)
                {
                    Obra *temp = malloc(sizeof(Obra));
                    if (!temp)
                    {
                        perror("Erro ao alocar memória");
                        close(fd);
                        return NULL;
                    }
                    sscanf(line, "%[^|]|%[^|]|%[^|]|%d|%s", temp->id, temp->title, temp->authors, &temp->year, temp->path);
                    if (strcmp(temp->id, id) == 0)
                    {
                        close(fd);
                        add_to_cache(cache, temp); // Adiciona à cache
                        return temp;
                    }
                    free(temp);
                }
                line_pos = 0;
            }
            else
            {
                line[line_pos++] = buffer[i];
            }
        }
    }
    
    close(fd);
    return NULL; // Retorna null se não encontrar a obra
}

// Liberta a memória da cache
void free_cache(Cache *cache)
{
    g_hash_table_destroy(cache->memory_cache);
    g_queue_free_full(cache->lru_list, free);
    free(cache);
}

// Remover uma obra tna cache e no disco
void remove_from_cache_and_disk(Cache *cache, const char *id)
{
    // cache
    if (g_hash_table_remove(cache->memory_cache, id))
    {
        g_queue_remove(cache->lru_list, id);
        cache->current_size--;
        printf("Obra %s removida da cache em memória.\n", id);
    }

    // disco
    int fd = open("documento.txt", O_RDONLY);
    if (fd == -1)
    {
        perror("Erro ao abrir documento.txt para leitura");
        return;
    }
    int temp_fd = open("temp.txt", O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (temp_fd == -1)
    {
        perror("Erro ao criar documento temporário");
        close(fd);
        return;
    }

    char buffer[1024];
    ssize_t bytes_read;
    while ((bytes_read = read(fd, buffer, sizeof(buffer))) > 0)
    {
        char *line = strtok(buffer, "\n");
        while (line != NULL)
        {
            char current_id[7];
            sscanf(line, "%[^|]", current_id);
            if (strcmp(current_id, id) != 0)
            {
                dprintf(temp_fd, "%s\n", line);
            }
            line = strtok(NULL, "\n");
        }
    }
    close(fd);
    close(temp_fd);
    remove("documento.txt");
    rename("temp.txt", "documento.txt");
    printf("Obra %s removida do disco.\n", id);
}

//--------função para tratar o pedido de adicionar uma obra (-a)

void handle_add(Rqst req, Cache *cache)
{
    printf("Adicionar obra...\n");

    // Criar uma obra
    Obra *obra = malloc(sizeof(Obra));
    if (obra == NULL)
    {
        perror("Erro ao alocar memória para a obra");
        _exit(1);
    }

    sscanf(req.arguments, "%[^|]|%[^|]|%d|%s", obra->title, obra->authors, &obra->year, obra->path);
    getId(obra->path, obra->id); // id da obra

    // Verificar se a obra já existe na tabela hash
    if (find_in_cache_or_disk(cache, obra->id) != NULL)
    {
        printf("Obra %s já se encontra indexada\n", obra->path);

        char client_fifo[64];
        snprintf(client_fifo, sizeof(client_fifo), "fifo_dclient-%d", req.pid);
        int fifo_dclient = open(client_fifo, O_WRONLY);
        
        if (fifo_dclient == -1)
        {
            perror("Erro ao abrir FIFO do cliente");
            _exit(1);
        }

        Rqst response = {.pid = req.pid, .type = ADICIONAR};
        snprintf(response.arguments, sizeof(response.arguments), "Obra %s já se encontra indexado", obra->path);
        
        if (write(fifo_dclient, &response, sizeof(Rqst)) == -1)
        {
            perror("Erro ao escrever no FIFO do cliente");
        }
        
        close(fifo_dclient);
        free(obra);
        return;
    }

    // Inserir a obra na tabela hash
    add_to_cache(cache, obra);
    printf("Obra adicionada com ID: %s\n", obra->id);

    // Adicionar a obra ao arquivo "documento.txt"
    int fd = open("documento.txt", O_WRONLY | O_CREAT | O_APPEND, 0644);
    if (fd == -1)
    {
        perror("Erro ao abrir o documento.txt");
        free(obra);
        _exit(1);
    }

    char buffer[1024];
    snprintf(buffer, sizeof(buffer), "%s|%s|%s|%d|%s\n", obra->id, obra->title, obra->authors, obra->year, obra->path);
    if (write(fd, buffer, strlen(buffer)) == -1)
    {
        perror("Erro ao escrever no documento.txt");
        close(fd);
        free(obra);
        _exit(1);
    }
    close(fd);

    // Responder ao cliente
    char client_fifo[64];
    snprintf(client_fifo, sizeof(client_fifo), "fifo_dclient-%d", req.pid);
    int fifo_dclient = open(client_fifo, O_WRONLY);
    if (fifo_dclient == -1)
    {
        perror("Erro ao abrir FIFO do cliente");
        free(obra);
        _exit(1);
    }

    Rqst response = {.pid = req.pid, .type = ADICIONAR};
    snprintf(response.arguments, sizeof(response.arguments), "Document %s indexed", obra->id);
    if (write(fifo_dclient, &response, sizeof(Rqst)) == -1)
    {
        perror("Erro ao escrever no FIFO do cliente");
    }
    close(fifo_dclient);
}

//--------função para tratar o pedido de remover uma obra (-d)

void handle_remove(Rqst req, Cache *cache)
{
    printf("Remover obra...\n");

    // Remover a obra da tabela hash
    Obra *obra_remover = find_in_cache_or_disk(cache, req.arguments);
    if (obra_remover == NULL)
    {
        printf("Obra não encontrada na tabela hash\n");
        return;
    }
    remove_from_cache_and_disk(cache, req.arguments);
    printf("Obra removida da tabela hash\n");

    // Remover a obra do arquivo "documento.txt"
    int fd_remover = open("documento.txt", O_RDWR);
    if (fd_remover == -1)
    {
        perror("Erro ao abrir o documento.txt");
        _exit(1);
    }

    char buffer_remover[1024];
    ssize_t bytes_read = read(fd_remover, buffer_remover, sizeof(buffer_remover));
    if (bytes_read == -1)
    {
        perror("Erro ao ler o documento.txt");
        close(fd_remover);
        _exit(1);
    }
    buffer_remover[bytes_read] = '\0';

    int fd_temp = open("temp.txt", O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd_temp == -1)
    {
        perror("Erro ao abrir o temp.txt");
        close(fd_remover);
        _exit(1);
    }

    char *line = strtok(buffer_remover, "\n");
    while (line != NULL)
    {
        if (strstr(line, req.arguments) == NULL)
        {
            write(fd_temp, line, strlen(line));
            write(fd_temp, "\n", 1);
        }
        line = strtok(NULL, "\n");
    }
    close(fd_temp);
    close(fd_remover);

    rename("temp.txt", "documento.txt");
    printf("Obra removida do documento.txt\n");

    // Responder ao cliente
    char client_fifo[64];
    snprintf(client_fifo, sizeof(client_fifo), "fifo_dclient-%d", req.pid);
    int fifo_dclient = open(client_fifo, O_WRONLY);
    if (fifo_dclient == -1)
    {
        perror("Erro ao abrir FIFO do cliente");
        _exit(1);
    }
    Rqst response = {.pid = req.pid, .type = REMOVER};
    snprintf(response.arguments, sizeof(response.arguments), "Index entry %s deleted", req.arguments);
    if (write(fifo_dclient, &response, sizeof(Rqst)) == -1)
    {
        perror("Erro ao escrever no FIFO do cliente");
    }
    close(fifo_dclient);
    free(obra_remover); // Libertar memória alocada para a obra
}

//--------função para tratar o pedido de pesquisar linhas (-l)

void handle_lines(Rqst req, Cache *cache)
{
    printf("Pesquisar linhas...\n");

    // Extrair a key e a keyword dos argumentos
    char key[64], keyword[64];
    sscanf(req.arguments, "%[^|]|%s", key, keyword);
    printf("Key: %s\n", key);
    printf("Keyword: %s\n", keyword);

    // Procurar a obra na tabela hash
    Obra *obra = find_in_cache_or_disk(cache, key);
    if (obra == NULL)
    {
        printf("Obra não encontrada: %s\n", key);

        // Responder ao cliente
        char client_fifo[64];
        snprintf(client_fifo, sizeof(client_fifo), "fifo_dclient-%d", req.pid);
        int fifo_dclient = open(client_fifo, O_WRONLY);
        if (fifo_dclient == -1)
        {
            perror("Erro ao abrir FIFO do cliente");
            _exit(1);
        }
        Rqst response;
        response.pid = req.pid;
        response.type = LINHAS;
        snprintf(response.arguments, sizeof(response.arguments), "Obra não encontrada");
        write(fifo_dclient, &response, sizeof(Rqst));
        close(fifo_dclient);
        return;
    }

    // Criar um pipe para comunicação entre processos
    int pipe_fd[2];
    if (pipe(pipe_fd) == -1)
    {
        perror("Erro ao criar pipe");
        _exit(1);
    }

    pid_t pid = fork();
    if (pid < 0)
    {
        perror("Erro ao criar processo filho");
        _exit(1);
    }
    else if (pid == 0)
    {
        // Processo filho: executar o comando grep
        close(pipe_fd[0]);               // Fechar o lado de leitura do pipe
        dup2(pipe_fd[1], STDOUT_FILENO); // Redirecionar a saída padrão para o pipe
        close(pipe_fd[1]);

        char path[512];
        sprintf(path, "%s/%s", cache->document_folder, obra->path);

        execlp("grep", "grep", "-c", keyword, path, NULL);
        perror("Erro ao executar grep");
        _exit(1);
    }
    else
    {
        // Processo pai: ler o resultado do pipe
        close(pipe_fd[1]); // Fechar o lado de escrita do pipe
        char result[16];
        ssize_t bytes_read = read(pipe_fd[0], result, sizeof(result) - 1);
        if (bytes_read == -1)
        {
            perror("Erro ao ler do pipe");
            close(pipe_fd[0]);
            _exit(1);
        }
        result[bytes_read] = '\0'; // Adicionar terminador nulo
        close(pipe_fd[0]);

        // Responder ao cliente
        char client_fifo[64];
        snprintf(client_fifo, sizeof(client_fifo), "fifo_dclient-%d", req.pid);
        int fifo_dclient = open(client_fifo, O_WRONLY);
        if (fifo_dclient == -1)
        {
            perror("Erro ao abrir FIFO do cliente");
            _exit(1);
        }
        Rqst response;
        response.pid = req.pid;
        response.type = LINHAS;
        snprintf(response.arguments, sizeof(response.arguments), "Número de linhas: %s", result);
        write(fifo_dclient, &response, sizeof(Rqst));
        close(fifo_dclient);
    }
}

//--------função para tratar o pedido de listar ids (-s)

void handle_list_ids(Rqst req, Cache *cache)
{
    char keyword[64];
    sscanf(req.arguments, "%63s", keyword);

    char client_fifo[64];
    snprintf(client_fifo, sizeof(client_fifo), "fifo_dclient-%d", req.pid);
    int fifo_dclient = open(client_fifo, O_WRONLY);
    if (fifo_dclient == -1)
    {
        perror("Erro ao abrir FIFO do cliente");
        _exit(1);
    }

    int fd = open("documento.txt", O_RDONLY);
    if (fd == -1)
    {
        perror("Erro ao abrir documento.txt");
        close(fifo_dclient);
        return;
    }

    char line[1024];
    int line_pos = 0;
    ssize_t bytes_read;
    int found_any = 0;
    char buffer[512];
    while ((bytes_read = read(fd, buffer, sizeof(buffer))) > 0)
    {
        for (ssize_t i = 0; i < bytes_read; i++)
        {
            if (buffer[i] == '\n' || line_pos >= (int)sizeof(line) - 1)
            {
                line[line_pos] = '\0';

                Obra obra;
                sscanf(line, "%[^|]|%[^|]|%[^|]|%d|%s", obra.id, obra.title, obra.authors, &obra.year, obra.path);

                pid_t pid = fork();
                if (pid == -1)
                {
                    perror("fork");
                    close(fd);
                    close(fifo_dclient);
                    return;
                }

                if (pid == 0)
                {
                    char path[512];
                    sprintf(path, "%s/%s", cache->document_folder, obra.path);

                    // Processo filho executa grep -q keyword obra.path
                    execlp("grep", "grep", "-q", keyword, path, NULL);
                    perror("Erro ao executar grep");
                    _exit(1);
                }
                else
                {
                    // Processo pai espera resultado do grep
                    int status;
                    waitpid(pid, &status, 0);
                    if (WIFEXITED(status) && WEXITSTATUS(status) == 0)
                    {
                        found_any = 1;
                        Rqst response = {.pid = req.pid, .type = LISTAR_IDS};
                        snprintf(response.arguments, sizeof(response.arguments), "ID: %s", obra.id);
                        write(fifo_dclient, &response, sizeof(Rqst));
                    }
                }

                line_pos = 0;
            }
            else
            {
                line[line_pos++] = buffer[i];
            }
        }
    }

    close(fd);

    if (!found_any)
    {
        Rqst response = {.pid = req.pid, .type = LISTAR_IDS};
        snprintf(response.arguments, sizeof(response.arguments), "Nenhum documento encontrado com a palavra-chave");
        write(fifo_dclient, &response, sizeof(Rqst));
    }

    Rqst response = {.pid = req.pid, .type = LISTAR_IDS};
    snprintf(response.arguments, sizeof(response.arguments), "end");
    write(fifo_dclient, &response, sizeof(Rqst));

    close(fifo_dclient);
}

//--------função para tratar o pedido de consultar uma obra (-c)

void handle_consult(Rqst req, Cache *cache)
{
    printf("Consultar obra...\n");

    char id[7];
    sscanf(req.arguments, "%s", id);
    Obra *obra = find_in_cache_or_disk(cache, id);
    
    // Responder ao cliente
    char client_fifo[64];
    snprintf(client_fifo, sizeof(client_fifo), "fifo_dclient-%d", req.pid);
    int fifo_dclient = open(client_fifo, O_WRONLY);
    if (fifo_dclient == -1)
    {
        perror("Erro ao abrir FIFO do cliente");
        _exit(1);
    }
    Rqst response;
    response.pid = req.pid;
    response.type = CONSULTAR;
    if (obra != NULL)
    {
        snprintf(response.arguments, sizeof(response.arguments),
            "Title: %s\nAuthors: %s\nYear: %d\nPath: %s",
            obra->title, obra->authors, obra->year, obra->path);
    }
    else
    {
        snprintf(response.arguments, sizeof(response.arguments), "Obra não encontrada");
    }
    ssize_t res = write(fifo_dclient, &response, sizeof(Rqst));
    if (res == -1)
    {
        perror("Erro ao escrever no FIFO do cliente");
        close(fifo_dclient);
        _exit(1);
    }
    printf("Resposta enviada ao cliente\n");
    close(fifo_dclient); // Fechar o FIFO do cliente
    free(obra);          // Libertar memória alocada para a obra
    printf("Obra consultada\n");
}

//-----------------------------------------------------------------------------------MAIN
int main(int argc, char *argv[])
{
    Cache *cache;
    srand(time(NULL));

    if (argc < 3)
    {
        printf("usage: %s <document folder> <max_entries>", argv[0]);
        return 1;
    }

    int N = atoi(argv[2]);
    char *document_folder = strdup(argv[1]);

    if (document_folder[strlen(document_folder) - 1] == '/')
        document_folder[strlen(document_folder) - 1] = '\0';

    // Inicializa o sistema de cache
    cache = init_cache(N, document_folder); // Defina o tamanho máximo do cache

    // criar fifo servidor
    int res = mkfifo(SERVER, 0640);
    if (res == -1 && errno != EEXIST)
    {
        perror("erro ao criar fifo");
        return -1;
    }

    printf("FIFO Criado\n");

    // abrir o fifo para leitura
    printf("Vou abrir o fifo para ler\n");
    int fifo_dserver = open(SERVER, O_RDONLY);
    if (fifo_dserver == -1)
    {
        perror("Erro ao abrir FIFO");
        return -1;
    }

    // abrir o fifo para escrita
    printf("Vou abrir o fifo do servidor para escrever...\n");
    int fifo_dserver_wr = open(SERVER, O_WRONLY);
    if (fifo_dserver_wr == -1)
    {
        perror("erro ao abrir fifo");
        return -1;
    }

    // Receber pedidos do cliente e ter um loop para estar sempre a receber
    ssize_t read_bytes;
    Rqst req;

    printf("\n Pronto para receber pedidos dos clientes...\n");

    while ((read_bytes = read(fifo_dserver, &req, sizeof(Rqst))) > 0)
    {

        // Processar o pedido recebido PRINTS SÒ PARA TESTES!!!!!
        printf("Recebi um pedido do cliente (PID: %d)\n", req.pid);
        printf("Tipo de pedido: %d\n", req.type);
        printf("Argumentos: <%s>\n", req.arguments);

        if (req.type == FECHAR)
        {
            // Enviar mensagem ao cliente
            char client_fifo[64];
            snprintf(client_fifo, sizeof(client_fifo), "fifo_dclient-%d", req.pid);
            int fifo_dclient = open(client_fifo, O_WRONLY);
            if (fifo_dclient != -1)
            {
                Rqst response = {.pid = req.pid, .type = FECHAR};
                snprintf(response.arguments, sizeof(response.arguments), "Server is shutting down");
                write(fifo_dclient, &response, sizeof(Rqst));
                close(fifo_dclient);
            }
            
            printf("Server is shutting down\n");
            
            break;
        }

        if (req.type == ADICIONAR || req.type == REMOVER)
        {
            switch (req.type)
            {

            case ADICIONAR: //-a
                handle_add(req, cache);
                break;

            case REMOVER: //-d
                handle_remove(req, cache);
                break;
            }
        }
        else
        {
            pid_t pid = fork();

            if (pid < 0)
            {
                perror("Erro ao criar o processo filho");
                continue;
            }
            else if (pid == 0)
            { // processo filho

                switch (req.type)
                {
                case LINHAS: //-l

                    handle_lines(req, cache);
                    break;

                case CONSULTAR: //-c
                    handle_consult(req, cache);
                    break;

                case LISTAR_IDS: //-s
                    handle_list_ids(req, cache);
                    break;

                default:
                    printf("Tipo de pedido desconhecido: %d\n", req.type);
                    break;
                }
                _exit(0);
            }
        }
    }

    free_cache(cache);
}