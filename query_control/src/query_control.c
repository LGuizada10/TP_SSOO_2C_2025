#include "query_control.h"

// Definición de variables globales (una sola vez en todo el proyecto)
t_log* log_qc = NULL;
t_config* config_qc = NULL;

char* IP_MASTER = NULL;
char* PUERTO_MASTER = NULL;

int fd_master = -1;

// -----------------------------------------------------------------------------
// INICIALIZACIÓN
// -----------------------------------------------------------------------------

void iniciar_config_query_control(char* ruta_config) {
    config_qc = config_create(ruta_config);
    if (config_qc == NULL) {
        printf("No se pudo abrir la configuración: %s\n", ruta_config);
        exit(EXIT_FAILURE);
    }

    IP_MASTER     = config_get_string_value(config_qc, "IP_MASTER");
    PUERTO_MASTER = config_get_string_value(config_qc, "PUERTO_MASTER");

    log_info(log_qc, "Configuración cargada. IP_MASTER=%s PUERTO_MASTER=%s",
             IP_MASTER, PUERTO_MASTER);
}

void inicializar_query_control(char* ruta_config) {
    log_qc = iniciar_logger("query_control.log", "QUERY_CONTROL", LOG_LEVEL_INFO);
    iniciar_config_query_control(ruta_config);
}

// -----------------------------------------------------------------------------
// CONEXIÓN Y COMUNICACIÓN CON MASTER
// -----------------------------------------------------------------------------

void conectarse_a_master(char* path_query, int prioridad) {
    log_info(log_qc, "Conectándose al Master...");
    fd_master = crear_conexion(IP_MASTER, PUERTO_MASTER);

    if (fd_master == -1) {
        cerrar_ordenado("No se pudo establecer conexión con Master");
    }

    // --- HANDSHAKE: envío de datos ---
    t_buffer* buffer = crear_buffer();
    cargar_string_al_buff(buffer, "HOLIS MASTER, SOY QUERY CONTROL");
    cargar_string_al_buff(buffer, path_query);
    cargar_int_al_buff(buffer, prioridad);

    t_paquete* paquete = crear_super_paquete(HANDSHAKE_MASTER_QUERY_CONTROL, buffer);
    enviar_paquete(paquete, fd_master);
    eliminar_paquete(paquete);

    log_info(log_qc, "Handshake enviado: path=%s prioridad=%d", path_query, prioridad);

    // --- Esperar respuestas del Master ---
    bool seguir = true;
    while (seguir) {
        op_code cod_op = recibir_operacion(fd_master);

        switch (cod_op) {
            case HANDSHAKE_MASTER_QUERY_CONTROL: {
                t_buffer* buffer_hs = recibir_buffer(fd_master);
                char* mensaje = extraer_string_buffer(buffer_hs);
                log_info(log_qc, "Recibido handshake de Master: %s", mensaje);
                free(mensaje);
                free(buffer_hs);
                break;
            }

            case QC_MSG_READ: {
                t_buffer* buffer_msg_read = recibir_buffer(fd_master);
                if (!buffer_msg_read) { cerrar_ordenado("Error recibiendo lectura"); }
            
                int size = extraer_int_buffer(buffer_msg_read);
                if (size <= 0) {
                    log_error(log_qc, "Error: tamaño inválido de lectura (%d)", size);
                    free(buffer_msg_read);
                    break;
                }
            
                void* contenido = extraer_buffer(buffer_msg_read);
            
                log_info(log_qc, "## Lectura recibida (%d bytes): \"%.*s\"",
                         size, size, (char*)contenido);
            
                free(contenido);
                free(buffer_msg_read);
            } break;
            

            case QC_MSG_FIN: {
                t_buffer* buffer_fin = recibir_buffer(fd_master);
                if (!buffer_fin) cerrar_ordenado("Error recibiendo fin");

                char* motivo = extraer_string_buffer(buffer_fin);
                free(buffer_fin);
                cerrar_ordenado(motivo);
                break;
            }

            case -1:
                log_error(log_qc, "El Master cerró la conexión.");
                seguir = false;
                break;

            default:
                log_warning(log_qc, "Código de operación desconocido (%d)", cod_op);
                break;
        }
    }
}

// -----------------------------------------------------------------------------
// FINALIZACIÓN Y MANEJO DE SEÑALES
// -----------------------------------------------------------------------------

void cerrar_ordenado(const char* motivo) {
    if (motivo)
        log_info(log_qc, "## Query Finalizada - %s", motivo);

    if (fd_master != -1) {
        close(fd_master);
        fd_master = -1;
    }

    if (config_qc) {
        config_destroy(config_qc);
        config_qc = NULL;
    }

    if (log_qc) {
        log_destroy(log_qc);
        log_qc = NULL;
    }

    exit(0);
}

void sig_handler(int sig) {
    (void)sig;
    cerrar_ordenado("Interrumpida por señal del sistema");
}

// -----------------------------------------------------------------------------
// MAIN
// -----------------------------------------------------------------------------

int main(int argc, char* argv[]) {
    if (argc < 4) {
        printf("Uso: ./query_control <config> <path_query> <prioridad>\n");
        return EXIT_FAILURE;
    }

    signal(SIGINT, sig_handler);
    signal(SIGTERM, sig_handler);

    inicializar_query_control(argv[1]);
    log_info(log_qc, "Iniciando Query Control...");

    conectarse_a_master(argv[2], atoi(argv[3]));
    return EXIT_SUCCESS;
}
