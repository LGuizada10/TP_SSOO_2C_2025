#include "./master.h"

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
   static void planificador_corto_plazo(void){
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
   static void asignar_query_a_worker(t_query* q, t_worker* w){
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
    t_worker* crear_estructura_worker(int id_worker,int socket_worker){
    t_worker* w = malloc(sizeof(t_worker));
    w->id = id_worker;
    w->socket_worker = socket_worker;
    w->id_query = -1;
    w->libre = true;

    pthread_mutex_lock(&mutex_lista_workers);
    list_add(lista_workers,w);
    pthread_mutex_unlock(&mutex_lista_workers);

    pthread_mutex_lock(&mutex_workers_libres);
    queue_push(cola_workers_libres,w);
    pthread_mutex_unlock(&mutex_workers_libres);
    sem_post(&sem_worker_disponible);

    return w;
}

/* ────────────────────────────────
   Queries: crear y encolar en READY
   ──────────────────────────────── */
   t_query* crear_estructura_query(const char* path,int prioridad,int socket_qc){
    t_query* q = malloc(sizeof(t_query));
    pthread_mutex_lock(&mutex_pid_query);
    q->id = pid_query++;
    pthread_mutex_unlock(&mutex_pid_query);
    strncpy(q->path,path,sizeof(q->path)-1);
    q->path[sizeof(q->path)-1]='\0';
    q->prioridad = prioridad;
    q->estado = READY;
    q->socket_qc = socket_qc;
    q->pc = 0;

    pthread_mutex_lock(&mutex_lista_querys);
    list_add(lista_querys,q);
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

static t_worker* pop_worker_libre(void){
    pthread_mutex_lock(&mutex_workers_libres);
    t_worker* w = queue_pop(cola_workers_libres);
    pthread_mutex_unlock(&mutex_workers_libres);
    return w;
}

/*──────────────────────────────────────────
 *          AGING
 *──────────────────────────────────────────*/
static void aging_ready(void){
    pthread_mutex_lock(&mutex_aging);
    
    while(!finalizar_master && TIEMPO_AGING > 0){
        // Calcular timeout absoluto
        struct timespec timeout;
        clock_gettime(CLOCK_REALTIME, &timeout);
        
        // Agregar TIEMPO_AGING en milisegundos
        long nanosec = timeout.tv_nsec + (TIEMPO_AGING * 1000000L);
        timeout.tv_sec += nanosec / 1000000000L;
        timeout.tv_nsec = nanosec % 1000000000L;
        
        // Esperar con timeout (no espera activa)
        int ret = pthread_cond_timedwait(&cond_aging, &mutex_aging, &timeout);
        
        // Si se desperto por timeout (ETIMEDOUT), aplicar aging
        if(ret == ETIMEDOUT){
            pthread_mutex_lock(&mutex_cola_ready);
            for(int i = 0; i < queue_size(cola_ready); i++){
                t_query* q = list_get(cola_ready->elements, i);
                if(q->prioridad > 0){
                    int anterior = q->prioridad;
                    q->prioridad--;
                    log_info(log_master, "## %d Cambio de prioridad: %d - %d", q->id, anterior, q->prioridad);
                }
            }
            pthread_mutex_unlock(&mutex_cola_ready);
        }
        // Si se desperto por signal (ret == 0), verificar finalizar_master
    }
    
    pthread_mutex_unlock(&mutex_aging);
}

/* ────────────────────────────────
   Globals auxiliares para búsquedas
   ──────────────────────────────── */
//    static int global_socket_qc_busqueda;
//    static int global_socket_worker_busqueda;
//    static int global_id_query_busqueda;

/* ────────────────────────────────
   Funciones auxiliares para list_find
   ──────────────────────────────── */

//    * t_person* find_by_name_contains(t_list* people, char* substring) {
// 	*     bool _name_contains(void* ptr) {
// 	*         t_person* person = (t_person*) ptr;
// 	*         return string_contains(person->name, substring);
// 	*     }
// 	*     return list_find(people, _name_contains);
// 	* }
   t_query* buscar_query_por_socket(t_list* queries, int socket_q){
        bool match_qc_by_socket(void* element) {
        t_query* q = (t_query*) element;
        return q->socket_qc == socket_q;
        }
    return list_find(queries, match_qc_by_socket);
   }
   
    t_worker* buscar_worker_por_socket(t_list* workers, int socket_w){
        bool match_worker_by_socket(void* element) {
        t_worker* w = (t_worker*) element;
        return w->socket_worker == socket_w;
        }
    return list_find(workers, match_worker_by_socket);
   }


    t_query* buscar_query_por_id(t_list* queries, int id_q){
        bool match_qc_by_id(void* element) {
        t_query* q = (t_query*) element;
        return q->id == id_q;
        }
    return list_find(queries, match_qc_by_id);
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

   static void comunicacion_con_query_control(int* socket_qc){
    int sock_qc = *(int*)socket_qc;
    // global_socket_qc_busqueda = sock_qc;
    bool conectado = true;
    while(conectado){
        op_code cod = recibir_operacion(sock_qc);
        if(cod == -1){
            // desconexión
            pthread_mutex_lock(&mutex_lista_querys);
            t_query* q = buscar_query_por_socket(lista_querys, sock_qc);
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

static void comunicacion_con_worker(int* socket_w){
    int sock_w = *(int*)socket_w;
    // global_socket_worker_busqueda = sock_w;
    bool key = true;
    while (key) {
        op_code cod_op_w = recibir_operacion(sock_w);
        if (cod_op_w == -1) {
            manejar_desconexion_worker(sock_w);
            close(sock_w);
            break;
        }

        log_info(log_master, "Codigo de operacion WORKER: %d", cod_op_w);

        t_worker* w = buscar_worker_por_socket(lista_workers, sock_w);

        switch (cod_op_w) {
        case WORKER_ENVIA_LECTURA: {
            t_buffer* b = recibir_buffer(sock_w);
            int qid = extraer_int_buffer(b);
            char* file = extraer_string_buffer(b);
            char* tag  = extraer_string_buffer(b);
            char* contenido = extraer_string_buffer(b);
            free(b);

            // global_id_query_busqueda = qid;
            t_query* q = buscar_query_por_id(lista_querys, qid);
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

            // global_id_query_busqueda = qid;
            t_query* q = buscar_query_por_id(lista_querys, qid);
            if (q && w) {
                log_info(log_master, "## Se terminó la Query %d en el Worker %d", q->id, w->id);

                t_buffer* bfin = crear_buffer();
                cargar_string_al_buff(bfin, "OK");
                t_paquete* p = crear_super_paquete(QC_MSG_FIN, bfin);
                enviar_paquete(p, q->socket_qc);
                eliminar_paquete(p);
                q->estado = EXIT;
                
                // LIBERAR EL WORKER para que pueda tomar otra query
                w->libre = true;
                w->id_query = -1;
                
                pthread_mutex_lock(&mutex_workers_libres);
                queue_push(cola_workers_libres, w);
                pthread_mutex_unlock(&mutex_workers_libres);
                
                sem_post(&sem_worker_disponible);
                
                log_info(log_master, "## Worker %d liberado y listo para nueva query", w->id);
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

 static void manejar_conexiones_entrantes(void){
    while(!finalizar_master){
        int* sock_cliente = malloc(sizeof(int));
        *sock_cliente = accept(fd_master,NULL,NULL);
        if(*sock_cliente<0){ free(sock_cliente); continue; }
        op_code cod = recibir_operacion(*sock_cliente);
        switch(cod){
            case HANDSHAKE_MASTER_QUERY_CONTROL:{
                t_buffer* b = recibir_buffer(*sock_cliente);
                char* mensaje = extraer_string_buffer(b);  // Extraer mensaje de handshake
                char* path = extraer_string_buffer(b);
                int prio = extraer_int_buffer(b);
                log_info(log_master,"Handshake QC recibido: %s", mensaje);
                free(mensaje);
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
    pthread_mutex_init(&mutex_aging,NULL);
    pthread_cond_init(&cond_aging,NULL);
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
