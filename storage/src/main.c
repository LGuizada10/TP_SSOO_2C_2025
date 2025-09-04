#include <utils/hello.h>


#include "server.h"

int main(int argc, char* argv[]) {
    saludar("storage");
    const char* config_path = "../storage.cfg";
    if (iniciar_servidor_storage(config_path)) {
        printf("Servidor Storage iniciado correctamente\n");
    } else {
        printf("Error al iniciar el servidor Storage\n");
        return 1;
    }
    return 0;
}
