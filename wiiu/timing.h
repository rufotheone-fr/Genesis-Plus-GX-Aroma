#ifndef WIIU_TIMING_H
#define WIIU_TIMING_H

void wiiu_timing_init(void);
int wiiu_timing_should_emulate(void);
void wiiu_timing_frame(void);
void wiiu_timing_pause(void);
void wiiu_timing_resume(void);
void wiiu_timing_shutdown(void);

#endif
