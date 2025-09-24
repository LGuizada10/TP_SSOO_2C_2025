#include "./master.h"

int pid_query = 0;


t_worker* crear_estructura_worker(int id_worker){
    t_worker* new_worker = malloc(sizeof(t_worker));
    new_worker->id = id_worker;
    new_worker->id_query = -1; // indica que está libre.
    new_worker->socket_worker = NULL;
    pthread_mutex_lock(lista_workers);
    list_add(lista_workers,new_worker);
    pthread_mutex_unlock(lista_workers);
    return new_worker;
}

t_query* crear_estructura_query (char* path, int prioridad){
    t_query* new_query = malloc(sizeof(t_query));
    pthread_mutex_lock(&mutex_pid_query);
    new_query->id = pid_query + 1;
    pthread_mutex_unlock(&mutex_pid_query);
    strcpy(new_query->path, path);
    new_query->prioridad = prioridad;
    new_query->estado = READY;
    log_info(log_master, "Nuevo Query Creado, PID: %d", new_query->id);
    return new_query;
}

void push_ready(t_query* query){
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
        case PLANIFICAR_QUERY:
            // 1) Recibir Query (Path y Prioridad) e inicializar estructuras
            t_buffer* query_recibida = crear_buffer();
            query_recibida = recibir_buffer(socket_query_control);
            char* path_archivo_query = extraer_string_buffer(query_recibida);
            int prioridad_query = extraer_int_buffer(query_recibida);
            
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
            case HANDSHAKE_MASTER_QUERY_CONTROL: // 1
                log_info(log_master, "Handshake de QUERY_CONTROL recibido.");
                // MENSAJE RECIBIDO
                t_buffer* buffer_mensaje_inicial_qc = recibir_buffer(*socket_cliente);
                char* mensaje_inicial_qc_recibido = extraer_string_buffer(buffer_mensaje_inicial_qc);
                log_info(log_master, "Mensaje recibido de QUERY: %s", mensaje_inicial_qc_recibido);
                char* path_query = extraer_string_buffer(buffer_mensaje_inicial_qc);
                int prioridad = extraer_int_buffer(buffer_mensaje_inicial_qc);
                char* prioridad_str = string_itoa(prioridad);
                free(buffer_mensaje_inicial_qc); // Ver si tira error.
                //free(mensaje_inicial_qc_recibido);
                // 1) Iniciar estructura query
                t_query* nueva_query = crear_estructura_query(path_query,prioridad);
                // 2) Enviar a cola Ready.
                push_ready(nueva_query);
                ///////////////////////////////////////////////////////////////
                // MENSAJE DE RESPUESTA
                const char* prefijo = "Hola soy el servidor Master, te acepte el mensaje de ";
                size_t len = strlen(prefijo) 
                        + strlen(mensaje_inicial_qc_recibido) 
                        + strlen(path_query) 
                        + strlen(prioridad_str) 
                        + 1;
                char* mensaje_a_enviar = malloc(len);
                if (mensaje_a_enviar == NULL) {
                    perror("malloc");
                    exit(EXIT_FAILURE);
                }
                mensaje_a_enviar[0] = '\0'; // inicializa como cadena vacía
                strcat(mensaje_a_enviar, prefijo);
                strcat(mensaje_a_enviar, mensaje_inicial_qc_recibido);
                strcat(mensaje_a_enviar,path_query);
                strcat(mensaje_a_enviar, prioridad_str);

                // ENVIAR RESPUESTA AL QUERY_CONTROL
                buffer_mensaje_inicial_qc = crear_buffer();
                cargar_string_al_buff(buffer_mensaje_inicial_qc,mensaje_a_enviar);
                // free(buffer_mensaje_inicial_qc); // Ver si tira error.
                t_paquete* paquete_para_enviar_al_qc = crear_super_paquete(HANDSHAKE_MASTER_QUERY_CONTROL,buffer_mensaje_inicial_qc);
                log_info(log_master, "Se envia mensaje al query %d", *socket_cliente);
                enviar_paquete(paquete_para_enviar_al_qc, *socket_cliente);
                eliminar_paquete(paquete_para_enviar_al_qc);
                // free(mensaje_inicial_qc_recibido);
                // CREO HILO DE COMUNICACIÓN
                pthread_t hilo_query_control;
                pthread_create(&hilo_query_control, NULL, (void*)comunicacion_con_query_control, socket_cliente);
                pthread_detach(hilo_query_control);
                free(prioridad_str);
                break;
            case HANDSHAKE_MASTER_WORKER: // 2
                log_info(log_master, "Handshake de WORKER recibido.");
                // MENSAJE RECIBIDO
                t_buffer* buffer_mensaje_inicial_w = recibir_buffer(*socket_cliente);
                int id_recibido = extraer_int_buffer(buffer_mensaje_inicial_w);
                log_info(log_master, "Mensaje recibido de WORKER: %d", id_recibido);
                free(buffer_mensaje_inicial_w); // Ver si tira error.
                // free(mensaje_inicial_w_recibido);
                // INICIAR ESTRUCTURA WORKER E INGRESAR A LISTA
                t_worker* nuevo_worker = crear_estructura_worker(id_recibido);
                // MENSAJE DE RESPUESTA
                buffer_mensaje_inicial_w = crear_buffer();
                const char* prefijo_w = "Hola soy el servidor Master, te acepte el mensaje de ";
                size_t len_w = strlen(prefijo_w) + strlen(string_itoa(id_recibido)) + 1; // +1 para '\0'
                char* mensaje_enviado = malloc(len_w);
                if (mensaje_enviado == NULL) {
                    perror("malloc");
                    exit(EXIT_FAILURE);
                }
                mensaje_enviado[0] = '\0'; // inicializa como cadena vacía
                strcat(mensaje_enviado, prefijo_w);
                strcat(mensaje_enviado, string_itoa(id_recibido));
                // ENVIAR RESPUESTA AL WORKER
                buffer_mensaje_inicial_w = crear_buffer();
                cargar_string_al_buff(buffer_mensaje_inicial_w,mensaje_enviado);
                // free(buffer_mensaje_inicial_w); // Ver si tira error.
                t_paquete* paquete_para_enviar_al_worker = crear_super_paquete(HANDSHAKE_MASTER_WORKER, buffer_mensaje_inicial_w);
                log_info(log_master, "Se envia mensaje al worker %d", *socket_cliente);
                enviar_paquete(paquete_para_enviar_al_worker, *socket_cliente);
                eliminar_paquete(paquete_para_enviar_al_worker);
                // free(mensaje_inicial_a_w);
                // CREO HILO DE COMUNICACIÓN
                pthread_t hilo_worker;
                pthread_create(&hilo_worker, NULL, (void*)comunicacion_con_worker, socket_cliente);
                pthread_detach(hilo_worker);
                break;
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
}

void iniciar_sem(){
    sem_init(&sem_query_ready,0,0);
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

void planificador_corto_plazo(){
    while(1){
        sem_wait(&sem_query_ready);
        if(strcmp(ALGORITMO_PLANIFICACION,"FIFO") && !queue_is_empty(cola_ready)){
            t_query* query_seleccionada = queue_pop(cola_ready);
            push_exec(query_seleccionada);
            log_info(log_master,"Se va a ejecutar una query! ID: %d",query_seleccionada->id);
            free(query_seleccionada);
        }
        
    }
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