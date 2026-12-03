#pragma once

#include "kvm/profile.h"

// The link to the KVM in use. What it needs depends on how the profile says the KVM is controlled.

// Starts the link.
void kvmSetup();

// True once the KVM can be controlled. For hotkeys that means the USB host has mounted the keyboard.
bool kvmReady();

// Runs the action. Returns false without doing anything if the KVM cannot be controlled right now.
bool kvmRun(const Action &action);
bool kvmRun(const KvmProfile &profile, const Action &action);
