// USAGE:
// gcc -o ikm ikm.c
// ./ikm 
// Try inserting / deleting a newline in the respective files to see incremental compilation working

#define IKM_IMPLEMENTATION
#define IKM_STRIP_PREFIXES
#include "ikm.h"

IKM_BUILD(argc, argv) {
    // Unused
    (void)argc;
    (void)argv;

    Cmd cmd = {0};              // command instance used for setting up and running commands
    Sb sb = {0};                // string builder instance
    File_Paths deps = {0};      // dependencies
    File_Paths c_sources = {0}; // .c files
    File_Paths o_files = {0};   // .o files
    bool any_rebuild = false;   // true if any file was rebuild
    
    read_entire_dir(".", &c_sources);              // Reads the pwd of the argv[0] (ikm)
    file_paths_filter(&c_sources, "+*.c", "-ikm.c");  // Filters to only include .c files except ikm.c


    da_foreach(const char *, c_file, &c_sources) {
        char *o_file = swap_ext(*c_file, ".o"); // main.c -> main.o
        // We check if get_dependencies failed because it fails when the .d file
        // is missing. in that case we want to always recompile. deps holds all dependencies
        if (!ikm_get_dependencies(o_file, &sb, &deps) ||
            ikm_needs_rebuild(o_file, deps.items, deps.count)) {
            // -MMD is important as this argument generates the .d files
            command_append(&cmd, "gcc", "-MMD", "-c", *c_file);
            if (!command_run(&cmd))
                return 1;
            any_rebuild = true;
        }
    
        cmd.count = 0;
        deps.count = 0;
        sb.count = 0;
        
        // o_file is allocated on the heap
        ikm_free(o_file);
    }
    
    // collect all .o files to link together when any file has been rebuilt
    if (any_rebuild) {
        read_entire_dir(".", &o_files);
        file_paths_filter(&o_files, "+*.o");

        command_append(&cmd, "gcc", "-o", "main");
        da_foreach(const char *, o_file, &o_files) {
            command_append(&cmd, *o_file);
        }

        if (!command_run(&cmd))
            return 1;
        cmd.count = 0;
    }
    
    // Run the executable
    command_append(&cmd, "./main");
    if (!command_run(&cmd))
        return 1;
    return 0;
}
