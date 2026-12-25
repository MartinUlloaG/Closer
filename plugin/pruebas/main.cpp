#include <juce_core/juce_core.h>
#include <iostream>

class Corredor : public juce::UnitTestRunner
{
    void logMessage (const juce::String& mensaje) override
    {
        std::cout << mensaje << std::endl;
    }
};

int main()
{
    Corredor corredor;
    corredor.setAssertOnFailure (false);
    corredor.runAllTests();

    int fallas = 0, aprobadas = 0;
    for (int i = 0; i < corredor.getNumResults(); ++i)
    {
        fallas    += corredor.getResult (i)->failures;
        aprobadas += corredor.getResult (i)->passes;
    }

    std::cout << "\n== " << aprobadas << " verificaciones aprobadas, " << fallas << " fallidas ==" << std::endl;
    return fallas > 0 ? 1 : 0;
}
