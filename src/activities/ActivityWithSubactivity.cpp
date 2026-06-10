#include "ActivityWithSubactivity.h"

void ActivityWithSubactivity::exitActivity() {
  if (subActivity) {
    subActivity->onExit();
    subActivity.reset();
  }
}

void ActivityWithSubactivity::enterNewActivity(Activity* activity) {
  subActivity.reset(activity);
  subActivity->onEnter();
}

void ActivityWithSubactivity::loop() {
  if (subActivity) {
    subActivity->loop();
  }
}

void ActivityWithSubactivity::onExit() {
  Activity::onExit();
  // Only call onExit on subActivity, do NOT reset (free) it here.
  // The destructor will handle cleanup. This prevents use-after-free when
  // onExit is triggered from within subActivity's own call stack
  // (e.g., reader back button → goToLibrary → global::exitActivity).
  if (subActivity) {
    subActivity->onExit();
  }
}
