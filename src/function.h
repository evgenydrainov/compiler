#pragma once

#include "base/base.h"

struct ProcInfo;
struct ProcDeclNode;

// TODO: maybe remove this struct and use ProcDeclNode instead?
struct Function
{
	string name;
	string linkName;

	ProcInfo *info;
	ProcDeclNode *declaration;

	// TODO: maybe remove, since we store 'declaration' now
	int frameSize;

	int numTimesReferenced;
};
