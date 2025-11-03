#include "./master.h"

// -----------------------------------------------------------------------------
// Definiciones reales de variables globales (una sola vez en todo el proyecto)
// -----------------------------------------------------------------------------

t_log* log_master = NULL;
t_config* config_master = NULL;

// Colas
t_queue* cola_ready = NULL;
t_queue* cola_exec = NULL;
t_queue* cola_exit = NULL;

// Workers y Querys
t_list* lista_querys = NULL;
t_list* lista_workers = NULL;
t_queue* cola_workers_libres = NULL;

// Mutex
pthread_mutex_t mutex_pid_query;
pthread_mutex_t mutex_cola_ready;
pthread_mutex_t mutex_cola_exec;
pthread_mutex_t mutex_cola_exit;
pthread_mutex_t mutex_lista_workers;
pthread_mutex_t mutex_workers_libres;
pthread_mutex_t mutex_lista_querys;

// Semáforos
sem_t sem_query_ready;
sem_t sem_worker_disponible;

// Configuración
char* ALGORITMO_PLANIFICACION = NULL;
int TIEMPO_AGING = 0;
char* PUERTO_ESCUCHA = NULL;




/*──────────────────────────────────────────
 *          PROTOTIPOS INTERNOS
 *──────────────────────────────────────────*/
void planificador_corto_plazo(void);
void asignar_query_a_worker(t_query* q, t_worker* w);
t_worker* pop_worker_libre(void);
void manejar_conexiones_entrantes(void);
void comunicacion_con_query_control(int* socket_qc);
void comunicacion_con_worker(int* socket_w);

/*──────────────────────────────────────────
 *          VARIABLES GLOBALES
 *──────────────────────────────────────────*/
int pid_query = 0;
int fd_master = -1;
bool finalizar_master = false;

/* ────────────────────────────────
   Planificador 
   ──────────────────────────────── */
   void planificador_corto_plazo(void){
    while(!finalizar_master){
        sem_wait(&sem_query_ready);
        sem_wait(&sem_worker_disponible);

        pthread_mutex_lock(&mutex_cola_ready);
        t_query* q = NULL;

        if(strcmp(ALGORITMO_PLANIFICACION,"FIFO")==0){
            q = queue_pop(cola_ready);
        } else if(strcmp(ALGORITMO_PLANIFICACION,"PRIORIDADES")==0){
            // búsqueda de menor número de prioridad
            if(!queue_is_empty(cola_ready)){
                int min_index = 0;
                int min_priority = ((t_query*)queue_peek(cola_ready))->prioridad;
                for(int i=0;i<queue_size(cola_ready);i++){
                    t_query* aux = list_get(cola_ready->elements,i);
                    if(aux->prioridad < min_priority){
                        min_priority = aux->prioridad;
                        min_index = i;
                    }
                }
                q = list_remove(cola_ready->elements,min_index);
            }
        }
        pthread_mutex_unlock(&mutex_cola_ready);

        t_worker* w = pop_worker_libre();
        if(!q || !w){
            if(w){
                pthread_mutex_lock(&mutex_workers_libres);
                queue_push(cola_workers_libres, w);
                pthread_mutex_unlock(&mutex_workers_libres);
                sem_post(&sem_worker_disponible);
            }
            continue;
        }

        asignar_query_a_worker(q,w);
        log_info(log_master,"Se va a ejecutar una query! ID: %d",q->id);
    }
}

/* ────────────────────────────────
   Asignación READY → EXEC
   ──────────────────────────────── */
   void asignar_query_a_worker(t_query* q, t_worker* w){
    q->estado = EXEC;
    w->id_query = q->id;
    w->libre = false;

    pthread_mutex_lock(&mutex_cola_exec);
    queue_push(cola_exec,q);
    pthread_mutex_unlock(&mutex_cola_exec);

    log_info(log_master,"## Se envía la Query %d (%d) al Worker %d",q->id,q->prioridad,w->id);

    t_buffer* buffer = crear_buffer();
    cargar_int_al_buff(buffer,q->id);
    cargar_string_al_buff(buffer,q->path);
    cargar_int_al_buff(buffer,q->pc);
    t_paquete* paquete = crear_super_paquete(MASTER_INICIA_QUERY_EN_WORKER,buffer);
    enviar_paquete(paquete,w->socket_worker);
    eliminar_paquete(paquete);
}

/* ────────────────────────────────
   FUNCIONES DE ESTRUCTURAS
   ──────────────────────────────── */
   t_worker* crear_estructura_worker(int id, int socket_worker) {
    t_worker* w = malloc(sizeof(t_worker));
    if (w == NULL) return NULL;

    w->id = id;
    w->socket_worker = socket_worker;
    w->id_query = -1;
    w->libre = true;

    // Asegurarse de que la lista global esté inicializada
    if (lista_workers == NULL)
        lista_workers = list_create();

    pthread_mutex_lock(&mutex_lista_workers);
    list_add(lista_workers, w);
    pthread_mutex_unlock(&mutex_lista_workers);

    return w;
}


/* ────────────────────────────────
   Queries: crear y encolar en READY
   ──────────────────────────────── */
   t_query* crear_estructura_query(const char* path, int prioridad, int socket_qc) {
    t_query* q = malloc(sizeof(t_query));
    if (q == NULL) return NULL;

    q->id = rand() % 10000;
    strncpy(q->path, path, PATH_MAX - 1);
    q->path[PATH_MAX - 1] = '\0';
    q->prioridad = prioridad;
    q->estado = READY;
    q->socket_qc = socket_qc;
    q->pc = 0;

    // Inicializar lista global si no existe
    if (lista_querys == NULL)
        lista_querys = list_create();

    pthread_mutex_lock(&mutex_lista_querys);
    list_add(lista_querys, q);
    pthread_mutex_unlock(&mutex_lista_querys);

    return q;
}


void push_ready(t_query* q){
    q->estado = READY;
    pthread_mutex_lock(&mutex_cola_ready);
    queue_push(cola_ready,q);
    pthread_mutex_unlock(&mutex_cola_ready);
    sem_post(&sem_query_ready);
}

t_worker* pop_worker_libre(void){
    pthread_mutex_lock(&mutex_workers_libres);
    t_worker* w = queue_pop(cola_workers_libres);
    pthread_mutex_unlock(&mutex_workers_libres);
    return w;
}

/*──────────────────────────────────────────
 *          AGING
 *──────────────────────────────────────────*/
void aging_ready(void){
    while(!finalizar_master && TIEMPO_AGING>0){
        usleep(TIEMPO_AGING*1000);
        pthread_mutex_lock(&mutex_cola_ready);
        for(int i=0;i<queue_size(cola_ready);i++){
            t_query* q = list_get(cola_ready->elements,i);
            if(q->prioridad>0){
                int anterior = q->prioridad;
                q->prioridad--;
                log_info(log_master,"## %d Cambio de prioridad: %d - %d",q->id,anterior,q->prioridad);
            }
        }
        pthread_mutex_unlock(&mutex_cola_ready);
    }
}

/* ────────────────────────────────
   Globals auxiliares para búsquedas
   ──────────────────────────────── */
   static int global_socket_qc_busqueda;
   static int global_socket_worker_busqueda;
   static int global_id_query_busqueda;

/* ────────────────────────────────
   Funciones auxiliares para list_find
   ──────────────────────────────── */
   bool match_qc_by_socket(void* element) {
    t_query* q = (t_query*) element;
    return q->socket_qc == global_socket_qc_busqueda;
    }

    bool match_worker_by_socket(void* element) {
        t_worker* w = (t_worker*) element;
        return w->socket_worker == global_socket_worker_busqueda;
    }

    bool match_query_by_id(void* element) {
        t_query* q = (t_query*) element;
        return q->id == global_id_query_busqueda;
    }


/* ────────────────────────────────
   Comunicación con QC / Worker
   ──────────────────────────────── */

   void manejar_desconexion_worker(int socket_worker) {
    pthread_mutex_lock(&mutex_lista_workers);
    for (int i = 0; i < list_size(lista_workers); i++) {
        t_worker* w = list_get(lista_workers, i);
        if (w->socket_worker == socket_worker) {
            log_info(log_master,
                     "## Se desconecta el Worker %d - Se finaliza la Query %d - Cantidad total de Workers: %d",
                     w->id, w->id_query, list_size(lista_workers));
            w->libre = false;
            break;
        }
    }
    pthread_mutex_unlock(&mutex_lista_workers);
}

   void comunicacion_con_query_control(int* socket_qc){
    int sock_qc = *(int*)socket_qc;
    global_socket_qc_busqueda = sock_qc;
    bool conectado = true;
    while(conectado){
        op_code cod = recibir_operacion(sock_qc);
        if(cod == -1){
            // desconexión
            pthread_mutex_lock(&mutex_lista_querys);
            t_query* q = list_find(lista_querys, match_qc_by_socket);
            pthread_mutex_unlock(&mutex_lista_querys);
            if(q){
                log_info(log_master,"## Se desconecta un Query Control. Se finaliza la Query %d con prioridad %d. Nivel multiprocesamiento %d",
                         q->id,q->prioridad,list_size(lista_workers));
                q->estado = EXIT;
            }
            conectado = false;
            close(sock_qc);
            break;
        }
        log_warning(log_master,"Operacion QC desconocida: %d",cod);
    }
}

void comunicacion_con_worker(int* socket_w){
    int sock_w = *(int*)socket_w;
    global_socket_worker_busqueda = sock_w;
    bool key = true;
    while (key) {
        op_code cod_op_w = recibir_operacion(sock_w);
        if (cod_op_w == -1) {
            manejar_desconexion_worker(sock_w);
            close(sock_w);
            break;
        }

        log_info(log_master, "Codigo de operacion WORKER: %d", cod_op_w);

        t_worker* w = list_find(lista_workers, match_worker_by_socket);

        switch (cod_op_w) {
        case WORKER_ENVIA_LECTURA: {
            t_buffer* b = recibir_buffer(sock_w);
            int qid = extraer_int_buffer(b);
            char* file = extraer_string_buffer(b);
            char* tag  = extraer_string_buffer(b);
            char* contenido = extraer_string_buffer(b);
            free(b);

            global_id_query_busqueda = qid;
            t_query* q = list_find(lista_querys, match_query_by_id);
            if (q && w) {
                log_info(log_master,
                         "## Se envía un mensaje de lectura de la Query %d en el Worker %d al Query Control",
                         q->id, w->id);

                t_buffer* bsend = crear_buffer();
                cargar_string_al_buff(bsend, contenido);
                t_paquete* p = crear_super_paquete(QC_MSG_READ, bsend);
                enviar_paquete(p, q->socket_qc);
                eliminar_paquete(p);
            }

            free(file);
            free(tag);
            free(contenido);
        } break;

        case WORKER_FIN_QUERY: {
            t_buffer* b = recibir_buffer(sock_w);
            int qid = extraer_int_buffer(b);
            free(b);

            global_id_query_busqueda = qid;
            t_query* q = list_find(lista_querys, match_query_by_id);
            if (q && w) {
                log_info(log_master, "## Se terminó la Query %d en el Worker %d", q->id, w->id);

                t_buffer* bfin = crear_buffer();
                cargar_string_al_buff(bfin, "OK");
                t_paquete* p = crear_super_paquete(QC_MSG_FIN, bfin);
                enviar_paquete(p, q->socket_qc);
                eliminar_paquete(p);
                q->estado = EXIT;
            }
        } break;

        default:
            log_warning(log_master, "Operacion desconocida de Worker: %d", cod_op_w);
            key = false;
        }
    }
}

/*──────────────────────────────────────────
 *          MANEJO DE CONEXIONES
 *──────────────────────────────────────────*/

 void manejar_conexiones_entrantes(void){
    while(!finalizar_master){
        int* sock_cliente = malloc(sizeof(int));
        *sock_cliente = accept(fd_master,NULL,NULL);
        if(*sock_cliente<0){ free(sock_cliente); continue; }
        op_code cod = recibir_operacion(*sock_cliente);
        switch(cod){
            case HANDSHAKE_MASTER_QUERY_CONTROL:{
                t_buffer* b = recibir_buffer(*sock_cliente);
                char* path = extraer_string_buffer(b);
                int prio = extraer_int_buffer(b);
                free(b);
                t_query* q = crear_estructura_query(path,prio,*sock_cliente);
                pthread_mutex_lock(&mutex_lista_workers);
                int cant = list_size(lista_workers);
                pthread_mutex_unlock(&mutex_lista_workers);
                log_info(log_master,"## Se conecta un Query Control para ejecutar la Query %s con prioridad %d - Id asignado: %d. Nivel multiprocesamiento %d",
                         path,prio,q->id,cant);
                push_ready(q);
                t_buffer* br = crear_buffer();
                cargar_string_al_buff(br,"QUERY_RECIBIDA");
                t_paquete* p = crear_super_paquete(HANDSHAKE_MASTER_QUERY_CONTROL,br);
                enviar_paquete(p,*sock_cliente);
                eliminar_paquete(p);
                pthread_t th;
                pthread_create(&th,NULL,(void*)comunicacion_con_query_control,sock_cliente);
                pthread_detach(th);
            } break;
            case HANDSHAKE_MASTER_WORKER:{
                t_buffer* b = recibir_buffer(*sock_cliente);
                int id = extraer_int_buffer(b);
                free(b);
                t_worker* w = crear_estructura_worker(id,*sock_cliente);
                (void)w;
                pthread_mutex_lock(&mutex_lista_workers);
                int cant = list_size(lista_workers);
                pthread_mutex_unlock(&mutex_lista_workers);
                log_info(log_master,"## Se conecta el Worker %d - Cantidad total de Workers: %d",id,cant);
                t_buffer* br = crear_buffer();
                cargar_string_al_buff(br,"WORKER_OK");
                t_paquete* p = crear_super_paquete(HANDSHAKE_MASTER_WORKER,br);
                enviar_paquete(p,*sock_cliente);
                eliminar_paquete(p);
                pthread_t th;
                pthread_create(&th,NULL,(void*)comunicacion_con_worker,sock_cliente);
                pthread_detach(th);
            } break;
            default:
                log_warning(log_master,"Handshake desconocido.");
                close(*sock_cliente);
                free(sock_cliente);
                break;
        }
    }
}

/* ────────────────────────────────
   INICIALIZACIÓN: colas, listas, sync, config
   ──────────────────────────────── */
   void iniciar_colas(void){
    cola_ready = queue_create();
    cola_exec = queue_create();
    cola_exit = queue_create();
    cola_workers_libres = queue_create();
}

void iniciar_listas(void){
    lista_querys = list_create();
    lista_workers = list_create();
}

void iniciar_mutex(void){
    pthread_mutex_init(&mutex_pid_query,NULL);
    pthread_mutex_init(&mutex_cola_ready,NULL);
    pthread_mutex_init(&mutex_cola_exec,NULL);
    pthread_mutex_init(&mutex_cola_exit,NULL);
    pthread_mutex_init(&mutex_lista_querys,NULL);
    pthread_mutex_init(&mutex_lista_workers,NULL);
    pthread_mutex_init(&mutex_workers_libres,NULL);
}

void iniciar_sem(void){
    sem_init(&sem_query_ready,0,0);
    sem_init(&sem_worker_disponible,0,0);
}

void iniciar_config_master(char* path){
    config_master = config_create(path);
    if(!config_master){printf("No se pudo abrir config\n"); exit(EXIT_FAILURE);}
    PUERTO_ESCUCHA = config_get_string_value(config_master,"PUERTO_ESCUCHA");
    ALGORITMO_PLANIFICACION = config_get_string_value(config_master,"ALGORITMO_PLANIFICACION");
    TIEMPO_AGING = config_get_int_value(config_master,"TIEMPO_AGING");
}

void inicializar_master(char* path){
    log_master = iniciar_logger("master.log","MASTER",LOG_LEVEL_INFO);
    iniciar_config_master(path);
    iniciar_mutex();
    iniciar_colas();
    iniciar_listas();
    iniciar_sem();
}

/*──────────────────────────────────────────
 *          MAIN
 *──────────────────────────────────────────*/
int main(int argc,char* argv[]){
    inicializar_master(argv[1]);
    log_info(log_master,"Iniciando Master");
    fd_master = iniciar_servidor(PUERTO_ESCUCHA,log_master,"SERVIDOR MASTER");
    pthread_t th_conex, th_plan, th_aging;
    pthread_create(&th_conex,NULL,(void*)manejar_conexiones_entrantes,NULL);
    pthread_detach(th_conex);
    pthread_create(&th_plan,NULL,(void*)planificador_corto_plazo,NULL);
    pthread_create(&th_aging,NULL,(void*)aging_ready,NULL);
    pthread_join(th_plan,NULL);
    pthread_join(th_aging,NULL);
    return 0;
}
