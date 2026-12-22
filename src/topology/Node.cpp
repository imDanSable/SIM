#include "Node.hpp"

void Node::fromJson(json_t* rootJ)
{
    const bool bypassed = isBypassed();
    Module::fromJson(rootJ);
    if (isBypassed() != bypassed) { noteMainStructure(); }
    noteOwnControls();
}

void Node::onReset(const ResetEvent& event)
{
    if (APP != nullptr && APP->engine != nullptr) { Module::onReset(event); }
    noteOwnControls();
}

void Node::onRandomize(const RandomizeEvent& event)
{
    Module::onRandomize(event);
    noteOwnControls();
}
