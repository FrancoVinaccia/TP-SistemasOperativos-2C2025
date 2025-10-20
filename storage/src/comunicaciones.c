#include "include/gestor.h"

// Recibo de Paquetes
t_file_tag* recibir_file_tag(int socket) {
    t_paquete* paquete = recibir_paquete(socket);
    t_file_tag* file_tag = deserializar_file_tag(paquete->buffer);
    eliminar_paquete(paquete);
    return file_tag;
}

t_file_tag* deserializar_file_tag(t_buffer* buffer) {
    void* stream = buffer->stream;
    int offset = 0;
    t_file_tag* file_tag = malloc(sizeof(t_file_tag));

    uint32_t tam_file;
    memcpy(&tam_file, stream + offset, sizeof(uint32_t));
    offset += sizeof(uint32_t);

    file_tag->file = malloc(tam_file);
    memcpy(file_tag->file, stream + offset, tam_file);
    offset += tam_file;

    uint32_t tam_tag;
    memcpy(&tam_tag, stream + offset, sizeof(uint32_t));
    offset += sizeof(uint32_t);

    file_tag->tag = malloc(tam_tag);
    memcpy(file_tag->tag, stream + offset, tam_tag);
    offset += tam_tag;

    return file_tag;
}

t_truncate* recibir_truncate(int socket) {
    t_paquete* paquete = recibir_paquete(socket);
    t_truncate* truncate = deserializar_truncate(paquete->buffer);
    eliminar_paquete(paquete);
    return truncate;
}

t_truncate* deserializar_truncate(t_buffer* buffer) {
    void* stream = buffer->stream;
    int offset = 0;
    t_truncate* truncate = malloc(sizeof(t_truncate));

    uint32_t tam_file;
    memcpy(&tam_file, stream + offset, sizeof(uint32_t));
    offset += sizeof(uint32_t);

    truncate->file = malloc(tam_file);
    memcpy(truncate->file, stream + offset, tam_file);
    offset += tam_file;

    uint32_t tam_tag;
    memcpy(&tam_tag, stream + offset, sizeof(uint32_t));
    offset += sizeof(uint32_t);

    truncate->tag = malloc(tam_tag);
    memcpy(truncate->tag, stream + offset, tam_tag);
    offset += tam_tag;

    memcpy(&truncate->tamanio, stream + offset, sizeof(int));
    offset += sizeof(int);

    return truncate;
}

t_inst_tag* recibir_tag(int socket) {
    t_paquete* paquete = recibir_paquete(socket);
    t_inst_tag* tag = deserializar_tag(paquete->buffer);
    eliminar_paquete(paquete);
    return tag;
}

t_inst_tag* deserializar_tag(t_buffer* buffer) {
    void* stream = buffer->stream;
    int offset = 0;
    t_inst_tag* tag = malloc(sizeof(t_inst_tag));

    uint32_t tam_file;
    memcpy(&tam_file, stream + offset, sizeof(uint32_t));
    offset += sizeof(uint32_t);

    tag->file = malloc(tam_file);
    memcpy(tag->file, stream + offset, tam_file);
    offset += tam_file;

    uint32_t tam_tag;
    memcpy(&tam_tag, stream + offset, sizeof(uint32_t));
    offset += sizeof(uint32_t);

    tag->tag = malloc(tam_tag);
    memcpy(tag->tag, stream + offset, tam_tag);
    offset += tam_tag;

    uint32_t tam_new_tag;
    memcpy(&tam_new_tag, stream + offset, sizeof(uint32_t));
    offset += sizeof(uint32_t);

    tag->new_tag = malloc(tam_new_tag);
    memcpy(tag->new_tag, stream + offset, tam_new_tag);
    offset += tam_new_tag;

    return tag;
}