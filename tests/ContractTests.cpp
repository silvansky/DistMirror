#include "PluginProcessor.h"
#include "testing/Processor.h"

static void scenario(DistMirrorProcessor&) {}

int main(int argc, char** argv)
{
    return kit::tests<DistMirrorProcessor>(argc, argv, scenario);
}
