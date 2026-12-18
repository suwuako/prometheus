#include <elf.h>
#include <stdlib.h>
#include <string.h>

#include "../headers/link.h"
#include "../headers/hashmap.h"
#include "../headers/dump_symbol_table.h"
#include "../headers/obj_metadata.h"
#include "headers/dump_elf_header.h"
#include "headers/dump_section_header.h"
#include "headers/misc.h"

static void same_emachine(Objdata *head) {
    printf("checking if emachine matches across all files...\n");
    Objdata *curr = head;
    uint64_t emachine = curr->eheader.e_machine;

    while (curr != NULL) {
        uint64_t curr_emachine = curr->eheader.e_machine;
        if (!shared_emachine(emachine, curr_emachine))
            fatal_error("Different e_machine detected");

        curr = curr->next;
    }
}

static void _start_exists(Objdata *head, Args args) {
    printf("checking if exactly one _start is defined across files...\n");
    Objdata *curr = head;
    int defined_start_refcount = 0;

    while (curr != NULL) {
        // for each file
        FILE *fd = fopen(curr->path, "r");
        Section_header sh_symtab = get_section_entry(curr->sheaders, curr->eheader, 0x2);
        Elf_header eh = curr->eheader;
        Section_header *sh = curr->sheaders;
        int entries = sh_symtab.sh_size / sh_symtab.sh_entsize;
        navigate_fd_to_symbol_table(fd, sh_symtab);

        for (int i = 0; i < enjtries; i++) {
            Elf64_Sym *entry = malloc(sizeof(Elf64_Sym));
            Elf64_Sym symtab_entry = read_symbol_entry(fd, sh_symtab, eh);
            memcpy(entry, &symtab_entry, sizeof(Elf64_Sym));

            char *name = get_symbol_name(eh, sh[sh_symtab.sh_link], symtab_entry.st_name, args, curr->path);

            if (symtab_entry.st_shndx == SHN_UNDEF) {
                free(name);
                free(entry);
                continue;
            }
            if (strcmp(name, "_start") == 0 && ELF64_ST_BIND(symtab_entry.st_info) == STB_GLOBAL) {
                defined_start_refcount++;
            }
            free(name);
            free(entry);
        }

        fclose(fd);
        curr = curr->next;
    }

    if (defined_start_refcount < 1) {
        fatal_error("No valid defined _start symbol");
    } else if (defined_start_refcount > 1) {
        fatal_error("multiple defined _start symbols");
    }
}

bool shared_emachine(uint64_t base, uint64_t input) {
    return base == input;
}

bool etype_is_et_rel(Elf_header *header) {
    return header->e_type == ET_REL;
}

// checks for stb_global symbol collision between files.
// drains the symtab hashmap and inserts into global hashmap
// collisions between equal values will crash
void stb_global_collision(Hashmap **file_symbols, Hashmap **globals, Objdata *filedata, Args args) {
    Hashmap *h_symbol = hashmap_pop(file_symbols);

    while (h_symbol != NULL) {
        char *sym_name = h_symbol->key;
        Elf64_Sym *symbol = h_symbol->entry;

        // check if symbol is global
        if (ELF64_ST_BIND(symbol->st_info) != STB_GLOBAL) {
            h_symbol = hashmap_pop(file_symbols);
            continue;
        }

        // check if global symbol exists
        Hashmap *h;
        if((h = hashmap_find(sym_name, globals)) != NULL) {
            fprintf(stderr, "%s \n%s\n", h->key, sym_name);
            fatal_error("conflicting STB_GLOBAL detected");
        }

        hashmap_visualiser(globals);
        hashmap_insert(sym_name, symbol, globals);
        hashmap_entry_free(h_symbol);
        h_symbol = hashmap_pop(file_symbols);
    }
}

// for linking to succeed:
//
// TODO:
// - [x] all files are relocatable (eheader->e_type is et_rel)
// - [x] same e_machine
// - [x] ensure no global bindings are shared between files
// - [ ] has a _start
// - [ ] every undefined symbol has a definition somewhere
// undefined external references (every symbol needs to have a corresponding address)
void validate_objmeta(Objdata *head, Args args) {
    same_emachine(head);
    _start_exists(head, args);

    printf("Checking std_global conflicts...\n");
    // ensure no global overlap
    Objdata *curr_obj = head;
    Hashmap **globals = hashmap_new();

    while (curr_obj != NULL) {
        Elf_header eheader = curr_obj->eheader;
        Section_header *sheader = curr_obj->sheaders;
        char *path = curr_obj->path;
        Hashmap **curr_symtab = curr_obj->symtab;

        if (!etype_is_et_rel(&eheader))
            fatal_error("File's e_type is not ET_REL");

        // we get a copy of allocated symtab because stb_global calls hashmap_pop 
        // which modifies the hashmap.
        Hashmap **symtab_dup = grab_symbol_table(eheader, sheader, args, path);

        printf("adding globals from %s\n", path);
        hashmap_visualiser(globals);
        stb_global_collision(symtab_dup, globals, curr_obj, args);
        hashmap_visualiser(globals);

        curr_obj = curr_obj->next;
    }
}

