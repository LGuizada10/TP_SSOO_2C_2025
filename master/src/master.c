#include "./master.h"

int pid_query = 0;
int fd_master = -1;


void planificador_corto_plazo(){
    while(1){
        // Espera bloqueante a que haya al menos UNA query en READY y UN worker libre
        sem_wait(&sem_query_ready);
        sem_wait(&sem_worker_disponible);

        // Tomo una query de READY
        pthread_mutex_lock(&mutex_cola_ready);
        t_query* q = queue_pop(cola_ready);
        pthread_mutex_unlock(&mutex_cola_ready);

        // Tomo un worker libre
        t_worker* w = pop_worker_libre();

        if (!q || !w){
            
            if (w){ 
                pthread_mutex_lock(&mutex_workers_libres);
                queue_push(cola_workers_libres, w);
                pthread_mutex_unlock(&mutex_workers_libres);
                sem_post(&sem_worker_disponible);
            }
            continue;
        }

        asignar_query_a_worker(q, w);
        log_info(log_master,"Se va a ejecutar una query! ID: %d", q->id);
    }
}


void asignar_query_a_worker(t_query* q, t_worker* w){
    // Estado interno
    q->estado = EXEC;
    w->id_query = q->id;
    w->libre = false;

    pthread_mutex_lock(&mutex_cola_exec);
    queue_push(cola_exec, q);
    pthread_mutex_unlock(&mutex_cola_exec);

    // Log “Se envía la Query <QUERY_ID> al Worker <WORKER_ID>”
    log_info(log_master, "## Se envía la Query %d al Worker %d", q->id, w->id);

    // Enviar al worker el inicio de ejecución (tu opcode y payload)
    t_buffer* buffer_query_en_worker = crear_buffer();
    cargar_int_al_buff(buffer_query_en_worker, q->id);
    cargar_string_al_buff(buffer_query_en_worker, q->path);
    cargar_int_al_buff(buffer_query_en_worker, q->pc);           // futuro: reanudar en PC si hubo desalojo
    t_paquete* paquete_query_en_worker = crear_super_paquete(MASTER_INICIA_QUERY_EN_WORKER, buffer_query_en_worker);
    enviar_paquete(paquete_query_en_worker, w->socket_worker);
    eliminar_paquete(paquete_query_en_worker);
    free(buffer_query_en_worker);
}


t_worker* crear_estructura_worker(int id_worker, int socket_worker){
    t_worker* new_worker = malloc(sizeof(t_worker));
    new_worker->id = id_worker;
    new_worker->socket_worker = socket_worker;
    new_worker->id_query = -1;
    new_worker->libre = true;

    pthread_mutex_lock(&mutex_lista_workers);
    list_add(lista_workers, new_worker);
    pthread_mutex_unlock(&mutex_lista_workers);

    // Worker libre disponible
    pthread_mutex_lock(&mutex_workers_libres);
    queue_push(cola_workers_libres, new_worker);
    pthread_mutex_unlock(&mutex_workers_libres);
    sem_post(&sem_worker_disponible);

    return new_worker;
}


t_query* crear_estructura_query (const char* path, int prioridad, int socket_qc){
    t_query* new_query = malloc(sizeof(t_query));
    pthread_mutex_lock(&mutex_pid_query);
    new_query->id = pid_query++;              // inicia en 0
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

    log_info(log_master, "Nuevo Query Creado, ID: %d, path: %s, prio: %d", new_query->id, new_query->path, new_query->prioridad);
    return new_query;
}

void push_ready(t_query* query){
    query->estado = READY;
    pthread_mutex_lock(&mutex_cola_ready);
    queue_push(cola_ready, query);
    pthread_mutex_unlock(&mutex_cola_ready);
    // Iniciar un semaforo para comenzar a planificar la query
    sem_post(&sem_query_ready);
}

void push_exec(t_query* query){
    pthread_mutex_lock(&mutex_cola_exec);
    queue_push(cola_exec, query);
    pthread_mutex_unlock(&mutex_cola_exec);
    // sem_post(&sem_query_exec); sirve?
}

t_worker* pop_worker_libre(){
    pthread_mutex_lock(&mutex_workers_libres);
    t_worker* w = queue_pop(cola_workers_libres);
    pthread_mutex_unlock(&mutex_workers_libres);
    return w;
}

void comunicacion_con_query_control(int* socket_qc){
    bool key = true;
    int socket_query_control = *(int*)socket_qc;
    while (key) {
        op_code cod_op_qc = recibir_operacion(socket_query_control);
        log_info(log_master, "Codigo de operacion QUERY_CONTROL: %d",cod_op_qc);
        switch (cod_op_qc) {
//             Al momento de recibir una Query por parte de un Query Control, 
// se le asignará un identificador único en todo el sistema, que será un valor autoincremental iniciado en 0. 
// Una vez hecho esto, se la dejará en el estado READY, donde estará a la espera de ser enviada a un Worker en 
// base al algoritmo de planificación elegido. Al momento de que se seleccione un Worker, la Query pasará del 
// estado READY al estado EXEC, y se procederá a esperar los mensajes de lectura recibidos para ser reenviados al Query Control, 
// o eventualmente el resultado final de la ejecución.
// La cantidad de Workers conectados nos indicará el grado de multiprocesamiento del sistema. El proceso Master será el responsable 
// de indicarle a cada Worker qué Query deberá ejecutar.
        
            
        default:
            log_warning(log_master,"Operacion desconocida. Numero de operación recibida: %d", cod_op_qc);
            key = false;
        }
    }
}

void comunicacion_con_worker(int* socket_w){
    bool key = true;
    int socket_worker = *(int*)socket_w;
    while (key) {
        op_code cod_op_w = recibir_operacion(socket_worker);
        log_info(log_master, "Codigo de operacion WORKER: %d",cod_op_w);
        switch (cod_op_w) {
        
        default:
            log_warning(log_master,"Operacion desconocida. Numero de operación recibida: %d", cod_op_w);
            key = false;
        }
    }
}

void manejar_conexiones_entrantes() {
    while (1) {
        log_info(log_master, "Esperando conexión de clientes...");
        int* socket_cliente = malloc(sizeof(int));
        if (socket_cliente == NULL) {
            exit(EXIT_FAILURE);
        }
        *socket_cliente = accept(fd_master, NULL, NULL);
        if (*socket_cliente < 0) {
            log_info(log_master, "socket recibido invalido: %d", *socket_cliente);
            free(socket_cliente);
            continue;
        }
        
        log_info(log_master, "Conexión establecida. Socket: %d", *socket_cliente);
        
        // Realizar handshake para identificar el cliente
        op_code cod_operacion = recibir_operacion(*socket_cliente);
        log_info(log_master, "Operacion modulo recibido : %d", cod_operacion); 

        switch (cod_operacion) {
            case HANDSHAKE_MASTER_QUERY_CONTROL: {
                t_buffer* buf = recibir_buffer(*socket_cliente);
                char* path_query = extraer_string_buffer(buf);
                int prioridad = extraer_int_buffer(buf);
                t_buffer_destroy(buf);
            
                t_query* nueva = crear_estructura_query(path_query, prioridad, *socket_cliente);
            
                // Cantidad de workers conectados (multiprocesamiento)
                pthread_mutex_lock(&mutex_lista_workers);
                int cant_workers = list_size(lista_workers);
                pthread_mutex_unlock(&mutex_lista_workers);
            
                log_info(log_master, "## Se conecta un Query Control para ejecutar la Query %s con prioridad %d - Id asignado: %d. Nivel multiprocesamiento %d",
                         path_query, prioridad, nueva->id, cant_workers);
            
                push_ready(nueva);
            
                // Si querés responder con un OK simple
                t_buffer* b = crear_buffer();
                cargar_string_al_buff(b, "QUERY_RECIBIDA");
                t_paquete* p = crear_super_paquete(HANDSHAKE_MASTER_QUERY_CONTROL, b);
                enviar_paquete(p, *socket_cliente);
                eliminar_paquete(p);
            
                // Hilo para seguir escuchando a ese QC (si hace falta)
                pthread_t hilo_qc;
                pthread_create(&hilo_qc, NULL, (void*)comunicacion_con_query_control, socket_cliente);
                pthread_detach(hilo_qc);
            } break;
            
            case HANDSHAKE_MASTER_WORKER: {
                t_buffer* buf = recibir_buffer(*socket_cliente);
                int worker_id = extraer_int_buffer(buf);
                t_buffer_destroy(buf);
            
                t_worker* w = crear_estructura_worker(worker_id, *socket_cliente);
            
                pthread_mutex_lock(&mutex_lista_workers);
                int cant_workers = list_size(lista_workers);
                pthread_mutex_unlock(&mutex_lista_workers);
            
                log_info(log_master, "## Se conecta el Worker %d - Cantidad total de Workers: %d", worker_id, cant_workers);
            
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



/* INICIALIZACIÓN DE MASTER: ESTRUCTURAS, CONFIG, ETC. */

void iniciar_colas(){
    // inicializo colas
    cola_ready = queue_create();
    cola_exec = queue_create();
    cola_exit = queue_create();
    cola_workers_libres = queue_create();
}

void iniciar_listas(){
    lista_querys = list_create();
    lista_workers = list_create();
}

void iniciar_mutex(){
    // inicializo mutex
    pthread_mutex_init(&mutex_pid_query, NULL);
    pthread_mutex_init(&mutex_cola_ready, NULL);
    pthread_mutex_init(&mutex_cola_exec, NULL);
    pthread_mutex_init(&mutex_cola_exit, NULL);
    pthread_mutex_init(&mutex_lista_querys, NULL);
    pthread_mutex_init(&mutex_lista_workers, NULL);
    pthread_mutex_init(&mutex_workers_libres, NULL);
}

void iniciar_sem(){
    sem_init(&sem_query_ready, 0, 0);
    sem_init(&sem_worker_disponible, 0, 0);
}

void iniciar_config_master(char* ruta_config){

    config_master = config_create(ruta_config);
	if(config_master  == NULL){
		printf("No se pudo encontrar la config\n");
		exit(EXIT_FAILURE);
	}
    PUERTO_ESCUCHA = config_get_string_value(config_master,"PUERTO_ESCUCHA");
	ALGORITMO_PLANIFICACION = config_get_string_value(config_master, "ALGORITMO_PLANIFICACION");
    TIEMPO_AGING = config_get_int_value(config_master, "TIEMPO_AGING");
    // LOG_LEVEL = config_get_string_value(config_master, "LOG_LEVEL");
}

void inicializar_master(char* config){
    log_master = iniciar_logger("master.log","master", LOG_LEVEL_INFO);
	iniciar_config_master(config);
    iniciar_mutex();
    iniciar_colas();
    iniciar_listas();
    iniciar_sem();
}


int main(int argc, char* argv[]) {
    inicializar_master(argv[1]);
    log_info(log_master, "Iniciando Master");
    fd_master = iniciar_servidor(PUERTO_ESCUCHA, log_master, "SERVIDOR MASTER!!");
    // manejar_conexiones_entrantes(); // Meter en hilo

    pthread_t manejar_conexiones;
    pthread_create(&manejar_conexiones, NULL, (void*)manejar_conexiones_entrantes, NULL);
    pthread_detach(manejar_conexiones);
    pthread_t hilo_pcp;
    pthread_create(&hilo_pcp, NULL, (void*)planificador_corto_plazo, NULL);
    pthread_join(hilo_pcp, NULL);
    return 0; 
}