/***********************************/

#include <assert.h>
#include <stdio.h>

#include <htils/basictypes.h>
#include <htils/thread.h>

#include <cheese/types.h>

#include <cheese/log.h>

/***********************************/

static void worker(void *arg) {
  i32 id = *(i32 *)arg;
  for (u32 i = 0; i < 100; i++)
    cheese_log_info("log worker %d line %u", id, i);
  cheese_log_warn_once("log warn once");
}

//
//
//

int main(void) {
  if (!freopen("/dev/null", "w", stderr))
    return 1;

  htils_thread_t threads[4] = {0};
  i32 ids[4] = {0, 1, 2, 3};

  for (u32 i = 0; i < 4; i++)
    assert(htils_thread_start(&threads[i], worker, &ids[i]));

  for (u32 i = 0; i < 4; i++)
    htils_thread_join(&threads[i]);

  printf("log: ok\n");
  return 0;
}
