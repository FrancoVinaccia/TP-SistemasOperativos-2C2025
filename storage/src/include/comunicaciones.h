#ifndef COMUNICACIONES_H_
#define COMUNICACIONES_H_

t_file_tag* recibir_file_tag(int);
t_file_tag* deserializar_file_tag(t_buffer*);
t_truncate* recibir_truncate(int);
t_truncate* deserializar_truncate(t_buffer*);
t_inst_tag* recibir_tag(int);
t_inst_tag* deserializar_tag(t_buffer*);

#endif //COMUNICACIONES_H_