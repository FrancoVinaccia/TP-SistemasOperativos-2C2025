#ifndef FUNCIONES_H_
#define FUNCIONES_H_

int create_file_tag(char*, char*);
int truncate(char*, char*, int);
int agrandar_file_tag(char*, t_tag*, int, int);
int achicar_file_tag(char*, t_tag*, int, int);
t_file* buscar_file(char*);
t_tag* buscar_tag(t_list*, char*);

#endif //FUNCIONES_H_