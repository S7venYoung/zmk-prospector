/* Host test: real nanopb codec and RPC handler; registration is stubbed. */
#include <assert.h>
#include <string.h>
#include "agent_status_rpc.c"
uint32_t host_ticks;
int main(void) {
 pb_callback_t response={0};
 for(unsigned state=0;state<=5;state++){
  zmk_custom_CallRequest request={.payload={.size=5,.bytes={8,state,16,240,46}}};
  assert(agent_request(&request,&response)); assert(test_response.accepted);
  assert(kurocat_agent_status_get()==state);
  uint8_t data[2];pb_ostream_t out=pb_ostream_from_buffer(data,2);
  assert(pb_encode(&out,s7venyoung_agent_status_Response_fields,&test_response));
  assert(out.bytes_written==2&&data[0]==8&&data[1]==1);
 }
 zmk_custom_CallRequest bad={.payload={.size=5,.bytes={8,99,16,240,46}}};
 assert(agent_request(&bad,&response)&&!test_response.accepted);
 assert(kurocat_agent_status_get()==5);
 bad.payload.size=1;bad.payload.bytes[0]=128;
 assert(agent_request(&bad,&response)&&!test_response.accepted);
 host_ticks=0xfffffff0;assert(kurocat_agent_status_set(2,1000)==0);
 host_ticks=500;assert(kurocat_agent_status_get()==2);
 host_ticks=1000;assert(kurocat_agent_status_get()==0);
 return 0;
}
