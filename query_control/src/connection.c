#include "connection.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "commons/config.h"
#include "commons/log.h"
#include "utils/client.h"

#define CONFIG_IP_MASTER "IP_MASTER"
#define CONFIG_PUERTO_MASTER "PUERTO_MASTER"
#define CONFIG_LOG_LEVEL "LOG_LEVEL"

bool conectar_a_master(const char* config_path) {
    t_config* config = config_create((char*)config_path);
    if (!config) {
        fprintf(stderr, "No se pudo abrir el archivo de configuración: %s\n", config_path);
        return false;
    }

    const char* ip_master = config_get_string_value(config, CONFIG_IP_MASTER);
    const char* puerto_master = config_get_string_value(config, CONFIG_PUERTO_MASTER);
    const char* log_level = config_get_string_value(config, CONFIG_LOG_LEVEL);

    t_log* local_logger = log_create("query_control.log", "QUERY_CONTROL", true, LOG_LEVEL_INFO);
    if (!local_logger) {
        fprintf(stderr, "No se pudo crear el logger\n");
        config_destroy(config);
        return false;
    }

    log_info(local_logger, "Conectando a Master en %s:%s", ip_master, puerto_master);

    int socket_master = crear_conexion((char*)ip_master, (char*)puerto_master);
    if (socket_master < 0) {
        log_error(local_logger, "No se pudo conectar al Master");
        log_destroy(local_logger);
        config_destroy(config);
        return false;
    }

    // Handshake con Master
    modulo_tipo modulo = QUERY_CONTROL;
    log_info(local_logger, "Valor de modulo a enviar en handshake: %d", modulo);
    int err = handshake_Client(socket_master, modulo, local_logger);
    if (err != 0) {
        log_error(local_logger, "Handshake con Master falló");
        liberar_conexion(socket_master);
        log_destroy(local_logger);
        config_destroy(config);
        return false;
    }
    log_info(local_logger, "Handshake con Master exitoso");

    // Agregar comunicación posteriormente

    // Cerrar conexión y limpiar
    liberar_conexion(socket_master);
    log_destroy(local_logger);
    config_destroy(config);
    return true;
}
