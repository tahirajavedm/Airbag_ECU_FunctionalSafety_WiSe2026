#pragma once
#include "Inputs.h"
#include "afs_types.h"
void role6Reset();
void role6Submit(const inputs::Sample& pair, bool enabled, bool linkOk);
void role6GetOutput(Role6Output *o);
