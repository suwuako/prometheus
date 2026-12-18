#ifndef SYMBOL_TABLE_H
#define SYMBOL_TABLE_H

#include <elf.h>


#include "linkedlist.h"
#include "hashmap.h"
#include "dump_elf_header.h"
#include "dump_section_header.h"


typedef struct symtab_entry {
    Elf64_Sym entry;
    char *name;
} Symtab_entry;

void navigate_fd_to_symbol_table(FILE *fd, Section_header sh);
Hashmap **grab_symbol_table(Elf_header elf_header, Section_header *section_header, Args args,
        char *fn);
char *get_symbol_name(Elf_header ehead, Section_header shead, int offset, Args args, char *fn);
LinkedList *grab_symbol_names(Elf_header eh, Section_header *sh, Args args, char *fn);

Elf64_Sym read_symbol_entry(FILE *fd, Section_header sh_symtab, Elf_header header);

#endif
