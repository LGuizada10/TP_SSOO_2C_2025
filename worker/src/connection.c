#include "connection.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "commons/config.h"
#include "commons/log.h"
#include "utils/client.h"

#define CONFIG_IP_MASTER "IP_MASTER"
#define CONFIG_PUERTO_MASTER "PUERTO_MASTER"
#define CONFIG_IP_STORAGE "IP_STORAGE"
#define CONFIG_PUERTO_STORAGE "PUERTO_STORAGE"
#define CONFIG_LOG_LEVEL "LOG_LEVEL"

bool conectar_a_storage_y_master(const char* config_path) {
    t_config* config = config_create((char*)config_path);
    if (!config) {
        fprintf(stderr, "No se pudo abrir el archivo de configuración: %s\n", config_path);
        return false;
    }

    const char* ip_master = config_get_string_value(config, CONFIG_IP_MASTER);
    const char* puerto_master = config_get_string_value(config, CONFIG_PUERTO_MASTER);
    const char* ip_storage = config_get_string_value(config, CONFIG_IP_STORAGE);
    const char* puerto_storage = config_get_string_value(config, CONFIG_PUERTO_STORAGE);
    const char* log_level = config_get_string_value(config, CONFIG_LOG_LEVEL);

    t_log* logger = log_create("worker.log", "WORKER", true, LOG_LEVEL_INFO);
    if (!logger) {
        fprintf(stderr, "No se pudo crear el logger\n");
        config_destroy(config);
        return false;
    }

    log_info(logger, "Conectando a Storage en %s:%s", ip_storage, puerto_storage);
    // Handshake con Storage
    modulo_tipo modulo = WORKER;
    int socket_storage = crear_conexion((char*)ip_storage, (char*)puerto_storage);
    if (socket_storage < 0) {
        log_error(logger, "No se pudo conectar a Storage");
        log_destroy(logger);
        config_destroy(config);
        return false;
    }
    int err_storage = handshake_Client(socket_storage, modulo, logger);
    if (err_storage != 0) {
        log_error(logger, "Handshake con Storage falló");
        liberar_conexion(socket_storage);
        log_destroy(logger);
        config_destroy(config);
        return false;
    }
    log_info(logger, "Handshake con Storage exitoso");

    // Handshake con Master
    log_info(logger, "Conectando a Master en %s:%s", ip_master, puerto_master);
    int socket_master = crear_conexion((char*)ip_master, (char*)puerto_master);
    if (socket_master < 0) {
        log_error(logger, "No se pudo conectar a Master");
        liberar_conexion(socket_storage);
        log_destroy(logger);
        config_destroy(config);
        return false;
    }
    int err_master = handshake_Client(socket_master, modulo, logger);
    if (err_master != 0) {
        log_error(logger, "Handshake con Master falló");
        liberar_conexion(socket_storage);
        liberar_conexion(socket_master);
        log_destroy(logger);
        config_destroy(config);
        return false;
    }
    log_info(logger, "Handshake con Master exitoso");

    // Aquí podrías enviar/recibir mensajes si lo necesitas

    // Cerrar conexiones y limpiar
    liberar_conexion(socket_storage);
    liberar_conexion(socket_master);
    log_destroy(logger);
    config_destroy(config);
    return true;
}
