#include <utils/hello.h>


#include "server.h"

int main(int argc, char* argv[]) {
    saludar("master");
    const char* config_path = "../master.cfg";
    if (iniciar_servidor_master(config_path)) {
        printf("Servidor iniciado correctamente\n");
    } else {
        printf("Error al iniciar el servidor\n");
        return 1;
    }
    return 0;
}
