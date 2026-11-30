// Compiled once per plugin, with that plugin's definitions (see CMakeLists.txt): says whether it was built as a kit plugin (the kit defines
// GRIMOIRE_NO_CLASSIC), which always opens in the Grimoire style. Without this the shared main.cpp object, compiled without the kit's
// definitions, could decide the style for every plugin: Vessel was drawn in the Classic gold, not its shipping lilac.
extern "C" bool shotIsKitPlugin()
{
#ifdef GRIMOIRE_NO_CLASSIC
    return true;
#else
    return false;
#endif
}
