/* pc_city_recipes.inc -- the city's pipelines made on the title screen from a shipped list (included by pc_city_vk.inc).
 * This port ships no such list: the city's pipelines come from the file of the last sessions (pc_city_pipes.inc) or are
 * made when a material is learned. What pc_city_vk.inc calls is here and does nothing. */
static struct { int on; } s_ca;
static void ca_ask(cv_pipe* e, const vk_eng_pipe* P) { (void)e; (void)P; }
static void ca_work(cv_pipe* e, u32 clamp, u32* spv, char* log, u32 log_size) { (void)e; (void)clamp; (void)spv; (void)log; (void)log_size; }
static void ca_save(int last) { (void)last; }
static void ca_close(void) { }
