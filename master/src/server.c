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
#include <unistd.h>
extern t_log* logger;

#define CONFIG_PUERTO_ESCUCHA "PUERTO_ESCUCHA"
#define CONFIG_LOG_LEVEL "LOG_LEVEL"

void manejar_cliente_master(int socket_cliente) {
    log_info(logger, "Atendiendo cliente en Master");
    // Agregar logica posteriormente
    close(socket_cliente);
}

bool iniciar_servidor_master(const char* config_path) {
    t_config* config = config_create((char*)config_path);
    if (!config) {
        fprintf(stderr, "No se pudo abrir el archivo de configuración: %s\n", config_path);
        return false;
    }

    const char* puerto_escucha = config_get_string_value(config, CONFIG_PUERTO_ESCUCHA);
    const char* log_level = config_get_string_value(config, CONFIG_LOG_LEVEL);

    logger = log_create("master.log", "MASTER", true, LOG_LEVEL_INFO);
    if (!logger) {
        fprintf(stderr, "No se pudo crear el logger\n");
        config_destroy(config);
        return false;
    }

    log_info(logger, "Iniciando servidor en puerto %s", puerto_escucha);

    void manejar_cliente_master(int socket_cliente) {
        log_info(logger, "Atendiendo cliente en Master");
        // Handshake con el cliente
        handshake_Server(socket_cliente, MASTER);
        // Agregar logica posteriormente
        close(socket_cliente);
    }

    server servidor_master;
    servidor_master.socket = getSocketServidor((char*)puerto_escucha);
    if (servidor_master.socket < 0) {
        log_error(logger, "No se pudo iniciar el servidor");
        log_destroy(logger);
        config_destroy(config);
        return false;
    }

    // Función de manejo de cliente
    servidor_master.f = manejar_cliente_master;

    log_info(logger, "Servidor iniciado correctamente. Esperando conexiones...");
    iniciar_servidor(&servidor_master);

    log_destroy(logger);
    config_destroy(config);
    return true;
}
