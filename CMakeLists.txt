idf_component_register(
    SRCS
        medomax_interpreter.c
        medomax_lexer.c
        medomax_parser.c
        medomax_eval.c
        medomax_types.c
        medomax_vm.c
        medomax_jit.c
    INCLUDE_DIRS "."
    REQUIRES ring0_kernel ring2_medo
)
