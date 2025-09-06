#include <utils/hello.h>
#include <main.h>

int main(int argc, char* argv[]) {
    inicializar_master(argv[1]);
    log_info(log_qc,"Iniciado Query Control");
    fd_query_control = crear_conexion(IP_FS,PUERTO_FS);
    return 0;
}

void inicializar_query_control(char* config){
    log_qc = iniciar_logger("query_control.log","QUERY_CONTROL", LOG_LEVEL_INFO);
    iniciar_config_query_control(config);
    fd_qc = iniciar_servidor(PUERTO_FS, log_qc, "SERVIDOR QUERY_CONTROL!!");
}
void iniciar_config_query_control(char* ruta_config){
    config_qc = config_create(ruta_config);
    if(config_qc  == NULL){
        printf("No se pudo encontrar la config\n");
        exit(EXIT_FAILURE);
    }
    IP_FS = config_get_string_value(config_qc, "IP_FS");
    PUERTO_FS = config_get_string_value(config_qc, "PUERTO_FS");
    LOG_LEVEL = config_get_int_value(config_qc, "LOG_LEVEL");
}