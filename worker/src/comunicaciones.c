#include "include/gestor.h"

// ENVIO DE PAQUETES
t_query* recibir_query(int socket) {
    t_paquete* paquete = recibir_paquete(socket);
    t_query* query = deserializar_query(paquete->buffer);
    eliminar_paquete(paquete);
    return query;
}

t_query* deserializar_query(t_buffer* buffer) {
    void* stream = buffer->stream;
    int offset = 0;
    t_query* query = malloc(sizeof(t_query));

    memcpy(&query->id, stream + offset, sizeof(uint32_t));
    offset += sizeof(uint32_t);

    uint32_t tam_path;
    memcpy(&tam_path, stream + offset, sizeof(uint32_t));
    offset += sizeof(uint32_t);

    query->path = malloc(tam_path);
    memcpy(query->path, stream + offset, tam_path);
    offset += tam_path;

    uint32_t tam_file;
    memcpy(&tam_file, stream + offset, sizeof(uint32_t));
    offset += sizeof(uint32_t);

    query->file = malloc(tam_file);
    memcpy(query->file, stream + offset, tam_file);
    offset += tam_file;

    uint32_t tam_tag;
    memcpy(&tam_tag, stream + offset, sizeof(uint32_t));
    offset += sizeof(uint32_t);

    query->tag = malloc(tam_tag);
    memcpy(query->tag, stream + offset, tam_tag);
    offset += tam_tag;

    memcpy(&query->pc, stream + offset, sizeof(int));
    offset += sizeof(int);

    return query;
}

// RECIBO DE PAQUETES