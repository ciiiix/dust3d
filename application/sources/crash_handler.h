#ifndef DUST3D_APPLICATION_CRASH_HANDLER_H_
#define DUST3D_APPLICATION_CRASH_HANDLER_H_

// Records the location of an unhandled crash into crash.log (plus crash.dmp)
// next to the executable, so an intermittent crash can be reported with its
// stack trace instead of only "it closed itself".
void installCrashHandler();

#endif
