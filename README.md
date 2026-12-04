GhostBox
 
A VST3 vocal-trick plugin for FL Studio (Windows). Drop a vocal, stack up to four
effects (Reverse Ghost, Stutter, Shimmer, Vocal Cloud, Lo-Fi Throw), render, and
drag the processed WAV into your project.
 
Building
 
You do not need to build locally. Push this repository to GitHub and the included
workflow (.github/workflows/build.yml) compiles GhostBox.vst3 on a Windows runner.
Download it from the Actions tab, then copy GhostBox.vst3 into
C:\Program Files\Common Files\VST3\ and scan for it in FL Studio.
 
JUCE and the Signalsmith Stretch pitch library are downloaded automatically by
CMake, so nothing else needs to be installed.
