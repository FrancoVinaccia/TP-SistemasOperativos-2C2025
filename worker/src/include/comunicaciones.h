#ifndef COMUNICACIONES_H_
#define COMUNICACIONES_H_

t_query* recibir_query(int socket);
t_query* deserializar_query(t_buffer* buffer)

#endif //COMUNICACIONES_H_