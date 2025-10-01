#include "./master.h"



/* ────────────────────────────────
   Globals
   ──────────────────────────────── */
int pid_query = 0;
int fd_master = -1;

/* ────────────────────────────────
   Planificador 
   ──────────────────────────────── */
static void planificador_corto_plazo(void){
    while(1){
        // Espera a que haya una query READY y un worker libre.
        sem_wait(&sem_query_ready);
        sem_wait(&sem_worker_disponible);

        // Tomo una query de READY
        pthread_mutex_lock(&mutex_cola_ready);
        t_query* q = queue_pop(cola_ready);
        pthread_mutex_unlock(&mutex_cola_ready);

        // Tomo un worker libre
        t_worker* w = pop_worker_libre();

        if (!q || !w){
            // Defensa: si saqué un worker pero no hay query, lo devuelvo
            if (w){
                pthread_mutex_lock(&mutex_workers_libres);
                queue_push(cola_workers_libres, w);
                pthread_mutex_unlock(&mutex_workers_libres);
                sem_post(&sem_worker_disponible);
            }
            continue;
        }

        asignar_query_a_worker(q, w);
        log_info(log_master, "Se va a ejecutar una query! ID: %d", q->id);
    }
}

/* ────────────────────────────────
   Asignación READY → EXEC
   ──────────────────────────────── */
static void asignar_query_a_worker(t_query* q, t_worker* w){
    // Estado interno
    q->estado = EXEC;
    w->id_query = q->id;
    w->libre = false;

    pthread_mutex_lock(&mutex_cola_exec);
    queue_push(cola_exec, q);
    pthread_mutex_unlock(&mutex_cola_exec);

    // Log requerido por enunciado
    log_info(log_master, "## Se envía la Query %d al Worker %d", q->id, w->id);

    // Enviar al worker inicio de ejecución (ajustá OPCODE y payload a tu protocolo)
    t_buffer* buffer_query_en_worker = crear_buffer();
    cargar_int_al_buff(buffer_query_en_worker, q->id);
    cargar_string_al_buff(buffer_query_en_worker, q->path);
    cargar_int_al_buff(buffer_query_en_worker, q->pc); // reservado para reanudación

    t_paquete* paquete_query_en_worker =
        crear_super_paquete(MASTER_INICIA_QUERY_EN_WORKER, buffer_query_en_worker);

    enviar_paquete(paquete_query_en_worker, w->socket_worker);

    eliminar_paquete(paquete_query_en_worker);
}

/* ────────────────────────────────
   Workers: crear y marcar libre
   ──────────────────────────────── */
t_worker* crear_estructura_worker(int id_worker, int socket_worker){
    t_worker* new_worker = malloc(sizeof(t_worker));
    new_worker->id = id_worker;
    new_worker->socket_worker = socket_worker;
    new_worker->id_query = -1;
    new_worker->libre = true;

    pthread_mutex_lock(&mutex_lista_workers);
    list_add(lista_workers, new_worker);
    pthread_mutex_unlock(&mutex_lista_workers);

    // Agregar a pool de libres y señalizar disponibilidad
    pthread_mutex_lock(&mutex_workers_libres);
    queue_push(cola_workers_libres, new_worker);
    pthread_mutex_unlock(&mutex_workers_libres);
    sem_post(&sem_worker_disponible);

    return new_worker;
}

/* ────────────────────────────────
   Queries: crear y encolar en READY
   ──────────────────────────────── */
t_query* crear_estructura_query(const char* path, int prioridad, int socket_qc){
    t_query* new_query = malloc(sizeof(t_query));

    pthread_mutex_lock(&mutex_pid_query);
    new_query->id = pid_query++;              // inicia en 0, autoincremental
    pthread_mutex_unlock(&mutex_pid_query);

    strncpy(new_query->path, path, sizeof(new_query->path)-1);
    new_query->path[sizeof(new_query->path)-1] = '\0';
    new_query->prioridad = prioridad;
    new_query->estado = READY;
    new_query->socket_qc = socket_qc;
    new_query->pc = 0;

    pthread_mutex_lock(&mutex_lista_querys);
    list_add(lista_querys, new_query);
    pthread_mutex_unlock(&mutex_lista_querys);

    log_info(log_master, "Nuevo Query Creado, ID: %d, path: %s, prio: %d",
             new_query->id, new_query->path, new_query->prioridad);

    return new_query;
}

void push_ready(t_query* query){
    query->estado = READY;
    pthread_mutex_lock(&mutex_cola_ready);
    queue_push(cola_ready, query);
    pthread_mutex_unlock(&mutex_cola_ready);
    sem_post(&sem_query_ready);
}

void push_exec(t_query* query){
    pthread_mutex_lock(&mutex_cola_exec);
    queue_push(cola_exec, query);
    pthread_mutex_unlock(&mutex_cola_exec);
}

/* ────────────────────────────────
   Pool de workers libres
   ──────────────────────────────── */
static t_worker* pop_worker_libre(void){
    pthread_mutex_lock(&mutex_workers_libres);
    t_worker* w = queue_pop(cola_workers_libres);
    pthread_mutex_unlock(&mutex_workers_libres);
    return w;
}

/* ────────────────────────────────
   Comunicación con QC / Worker
   ──────────────────────────────── */
static void comunicacion_con_query_control(int* socket_qc){
    bool key = true;
    int socket_query_control = *(int*)socket_qc;
    while (key) {
        op_code cod_op_qc = recibir_operacion(socket_query_control);
        log_info(log_master, "Codigo de operacion QUERY_CONTROL: %d", cod_op_qc);
        switch (cod_op_qc) {
        default:
            log_warning(log_master, "Operacion desconocida de QC: %d", cod_op_qc);
            key = false;
        }
    }
}

static void comunicacion_con_worker(int* socket_w){
    bool key = true;
    int socket_worker = *(int*)socket_w;
    while (key) {
        op_code cod_op_w = recibir_operacion(socket_worker);
        log_info(log_master, "Codigo de operacion WORKER: %d", cod_op_w);
        switch (cod_op_w) {
        default:
            log_warning(log_master, "Operacion desconocida de Worker: %d", cod_op_w);
            key = false;
        }
    }
}

/* ────────────────────────────────
   Aceptar conexiones y handshake
   ──────────────────────────────── */
static void manejar_conexiones_entrantes(void) {
    while (1) {
        log_info(log_master, "Esperando conexión de clientes...");
        int* socket_cliente = malloc(sizeof(int));
        if (!socket_cliente) exit(EXIT_FAILURE);

        *socket_cliente = accept(fd_master, NULL, NULL);
        if (*socket_cliente < 0) {
            log_info(log_master, "socket recibido invalido: %d", *socket_cliente);
            free(socket_cliente);
            continue;
        }

        log_info(log_master, "Conexión establecida. Socket: %d", *socket_cliente);

        // Handshake identificador
        op_code cod_operacion = recibir_operacion(*socket_cliente);
        log_info(log_master, "Operacion modulo recibido : %d", cod_operacion);

        switch (cod_operacion) {

        case HANDSHAKE_MASTER_QUERY_CONTROL: {
            t_buffer* buf = recibir_buffer(*socket_cliente);
            char* path_query = extraer_string_buffer(buf);
            int prioridad    = extraer_int_buffer(buf);
            free(buf);

            t_query* nueva = crear_estructura_query(path_query, prioridad, *socket_cliente);

            // Cantidad de workers conectados (multiprocesamiento)
            pthread_mutex_lock(&mutex_lista_workers);
            int cant_workers = list_size(lista_workers);
            pthread_mutex_unlock(&mutex_lista_workers);

            log_info(log_master,
                "## Se conecta un Query Control para ejecutar la Query %s con prioridad %d "
                "- Id asignado: %d. Nivel multiprocesamiento %d",
                path_query, prioridad, nueva->id, cant_workers);

            push_ready(nueva);

            t_buffer* b = crear_buffer();
            cargar_string_al_buff(b, "QUERY_RECIBIDA");
            t_paquete* p = crear_super_paquete(HANDSHAKE_MASTER_QUERY_CONTROL, b);
            enviar_paquete(p, *socket_cliente);
            eliminar_paquete(p);


            pthread_t hilo_qc;
            pthread_create(&hilo_qc, NULL, (void*)comunicacion_con_query_control, socket_cliente);
            pthread_detach(hilo_qc);
        } break;

        case HANDSHAKE_MASTER_WORKER: {
            t_buffer* buf = recibir_buffer(*socket_cliente);
            int worker_id = extraer_int_buffer(buf);
            free(buf);

            t_worker* w = crear_estructura_worker(worker_id, *socket_cliente);
            (void)w; // evita warning si todavía no lo usás

            pthread_mutex_lock(&mutex_lista_workers);
            int cant_workers = list_size(lista_workers);
            pthread_mutex_unlock(&mutex_lista_workers);

            log_info(log_master, "## Se conecta el Worker %d - Cantidad total de Workers: %d",
                     worker_id, cant_workers);

            // ACK opcional
            t_buffer* b = crear_buffer();
            cargar_string_al_buff(b, "WORKER_OK");
            t_paquete* p = crear_super_paquete(HANDSHAKE_MASTER_WORKER, b);
            enviar_paquete(p, *socket_cliente);
            eliminar_paquete(p);

            pthread_t hilo_worker;
            pthread_create(&hilo_worker, NULL, (void*)comunicacion_con_worker, socket_cliente);
            pthread_detach(hilo_worker);
        } break;

        default:
            log_warning(log_master, "Handshake desconocido. Cerrando conexión.");
            close(*socket_cliente);
            free(socket_cliente);
            break;
        }
    }
}

/* ────────────────────────────────
   INICIALIZACIÓN: colas, listas, sync, config
   ──────────────────────────────── */
void iniciar_colas(void){
    cola_ready = queue_create();
    cola_exec  = queue_create();
    cola_exit  = queue_create();
    cola_workers_libres = queue_create();
}

void iniciar_listas(void){
    lista_querys  = list_create();
    lista_workers = list_create();
}

void iniciar_mutex(void){
    pthread_mutex_init(&mutex_pid_query, NULL);
    pthread_mutex_init(&mutex_cola_ready, NULL);
    pthread_mutex_init(&mutex_cola_exec, NULL);
    pthread_mutex_init(&mutex_cola_exit, NULL);
    pthread_mutex_init(&mutex_lista_querys, NULL);
    pthread_mutex_init(&mutex_lista_workers, NULL);
    pthread_mutex_init(&mutex_workers_libres, NULL);
}

void iniciar_sem(void){
    sem_init(&sem_query_ready,       0, 0);
    sem_init(&sem_worker_disponible, 0, 0);
}

void iniciar_config_master(char* ruta_config){
    config_master = config_create(ruta_config);
    if(!config_master){
        printf("No se pudo encontrar la config\n");
        exit(EXIT_FAILURE);
    }
    PUERTO_ESCUCHA         = config_get_string_value(config_master, "PUERTO_ESCUCHA"); // char*
    ALGORITMO_PLANIFICACION = config_get_string_value(config_master, "ALGORITMO_PLANIFICACION");
    TIEMPO_AGING            = config_get_int_value(config_master, "TIEMPO_AGING");
}

void inicializar_master(char* config){
    log_master = iniciar_logger("master.log", "MASTER", LOG_LEVEL_INFO);
    iniciar_config_master(config);
    iniciar_mutex();
    iniciar_colas();
    iniciar_listas();
    iniciar_sem();
}

/* ────────────────────────────────
   main
   ──────────────────────────────── */
int main(int argc, char* argv[]) {
    inicializar_master(argv[1]);
    log_info(log_master, "Iniciando Master");

    fd_master = iniciar_servidor(PUERTO_ESCUCHA, log_master, "SERVIDOR MASTER!!");

    // Conexiones entrantes en hilo aparte
    pthread_t th_conex;
    pthread_create(&th_conex, NULL, (void*)manejar_conexiones_entrantes, NULL);
    pthread_detach(th_conex);

    // Planificador en hilo dedicado
    pthread_t th_pcp;
    pthread_create(&th_pcp, NULL, (void*)planificador_corto_plazo, NULL);
    pthread_join(th_pcp, NULL);

    return 0;
}
