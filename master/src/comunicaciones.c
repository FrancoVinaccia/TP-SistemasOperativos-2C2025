#include "include/gestor.h"

// ENVIO DE PAQUETES

void enviar_query_worker(int socket, t_query* query) {
    t_paquete* paquete = crear_paquete_con_codigo_de_operacion(QUERY);

    uint32_t path_len = strlen(query->path) + 1; // +1 por '\0'

    paquete->buffer->size = sizeof(uint32_t)   // qid
                          + sizeof(int)        // pc
                          + sizeof(uint32_t)   // longitud del path
                          + path_len;          // path

    paquete->buffer->stream = malloc(paquete->buffer->size);
    int desplazamiento = 0;

    memcpy(paquete->buffer->stream + desplazamiento, &query->qid, sizeof(uint32_t));
    desplazamiento += sizeof(uint32_t);

    memcpy(paquete->buffer->stream + desplazamiento, &path_len, sizeof(uint32_t));
    desplazamiento += sizeof(uint32_t);
    
    memcpy(paquete->buffer->stream + desplazamiento, query->path, path_len);
    desplazamiento += path_len;
    
    memcpy(paquete->buffer->stream + desplazamiento, &query->pc, sizeof(int));
    desplazamiento += sizeof(int);

    if (enviar_paquete(paquete, socket) == -1) {
        log_error(LOGGER_MASTER, "Error al enviar el proceso al worker");
    }
    eliminar_paquete(paquete);
}

//estado = 1 exito, = 0 error
void enviar_finalizacion_query(int socket, int estado) {
    t_paquete* paquete = crear_paquete_con_codigo_de_operacion(FIN_QUERY);

    paquete->buffer->size = sizeof(int);
    paquete->buffer->stream = malloc(paquete->buffer->size);

    memcpy(paquete->buffer->stream, &estado, sizeof(int));

    if (enviar_paquete(paquete, socket) == -1) {
        log_error(LOGGER_MASTER, "Error al enviar finalización de query al worker");
    }

    eliminar_paquete(paquete);
}




// RECIBO DE PAQUETES
t_handshake_query* recibir_handshake_query(int socket) {
    t_paquete* paquete = recibir_paquete(socket);
    t_handshake_query* handshake = deserializar_handshake_query(paquete->buffer);
    eliminar_paquete(paquete);
    return handshake;
}

t_handshake_query* deserializar_handshake_query(t_buffer* buffer) {
    void* stream = buffer->stream;
    int offset = 0;
    t_handshake_query* handshake = malloc(sizeof(t_handshake_query));

    uint32_t tam_query;
    memcpy(&tam_query, stream + offset, sizeof(uint32_t));
    offset += sizeof(uint32_t);

    handshake->query = malloc(tam_query);
    memcpy(handshake->query, stream + offset, tam_query);
    offset += tam_query;

    memcpy(&handshake->prioridad, stream + offset, sizeof(int));

    return handshake;
}

