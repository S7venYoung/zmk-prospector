#include <pb.h>
typedef struct { struct { pb_size_t size; pb_byte_t bytes[64]; } payload; } zmk_custom_CallRequest;
struct zmk_rpc_custom_subsystem_meta { int security; };
#define ZMK_STUDIO_RPC_HANDLER_UNSECURED 0
#define ZMK_RPC_CUSTOM_SUBSYSTEM(id,meta,handler)
#define ZMK_RPC_CUSTOM_SUBSYSTEM_RESPONSE_BUFFER(id,type) static type test_response
#define ZMK_RPC_CUSTOM_SUBSYSTEM_RESPONSE_BUFFER_ALLOCATE(id,encoded) ((void)(encoded), &test_response)
