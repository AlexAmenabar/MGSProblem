#pragma once

class JobQueue;

void writeSimulationResults(const char *allocationFilename, const char *summaryFilename, const char *reconfAllocationFilename, JobQueue *fQueue, unsigned int makespan);
