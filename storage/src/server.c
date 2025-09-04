#include <unistd.h>
#include "commons/log.h"
extern t_log* logger;
#include <unistd.h>
#include "server.h"
#include <utils/commons.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "commons/config.h"
#include "commons/log.h"
#include "utils/server.h"

#define CONFIG_PUERTO_ESCUCHA "PUERTO_ESCUCHA"
#define CONFIG_LOG_LEVEL "LOG_LEVEL"
void manejar_cliente_storage(int socket_cliente) {
    log_info(logger, "Atendiendo cliente en Storage");
    // Handshake con el cliente
    handshake_Server(socket_cliente, STORAGE);
    // Agregar logica posteriormente
    close(socket_cliente);
}
bool iniciar_servidor_storage(const char* config_path) {
    t_config* config = config_create((char*)config_path);
    if (!config) {
        fprintf(stderr, "No se pudo abrir el archivo de configuración: %s\n", config_path);
        return false;
    }

    const char* puerto_escucha = config_get_string_value(config, CONFIG_PUERTO_ESCUCHA);
    const char* log_level = config_get_string_value(config, CONFIG_LOG_LEVEL);

    logger = log_create("storage.log", "STORAGE", true, LOG_LEVEL_INFO);
    if (!logger) {
        fprintf(stderr, "No se pudo crear el logger\n");
        config_destroy(config);
        return false;
    }

    log_info(logger, "Iniciando servidor Storage en puerto %s", puerto_escucha);

    server servidor_storage;
    servidor_storage.socket = getSocketServidor((char*)puerto_escucha);
    if (servidor_storage.socket < 0) {
        log_error(logger, "No se pudo iniciar el servidor Storage");
        log_destroy(logger);
        config_destroy(config);
        return false;
    }

    // Asignar función de manejo de cliente
    servidor_storage.f = manejar_cliente_storage;

    log_info(logger, "Servidor Storage iniciado correctamente. Esperando conexiones...");
    iniciar_servidor(&servidor_storage);

    // Nunca llega aquí porque iniciar_servidor es un bucle infinito
    log_destroy(logger);
    config_destroy(config);
    return true;
}
