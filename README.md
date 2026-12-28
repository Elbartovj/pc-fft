# PC FFT

Send desktop audio or the sound of one application to **External FFT** in Resolume Arena. The Windows app includes a stereo ASIO driver and a live spectrum display.

[Download for Windows 11 x64](https://github.com/Elbartovj/pc-fft/releases/latest/download/PCFFT-x64.zip) · [Guide en français](LIRE-MOI.txt)

![PC FFT spectrum and audio source controls](Apercu.png)

## First run

1. Extract the archive and run PCFFT-2.exe. Choose **Tout le PC** or an open window.
2. To use the spectrum alone, leave External FFT unchecked and click **Démarrer**.
3. For Arena, close the host and use **Activer ASIO** once. Windows requests administrator rights to install the bundled driver. Choose your default Windows playback device before opening Arena.
4. Enable **External FFT** in PC FFT, start capture, then select PC FFT ASIO in Arena at 44.1 kHz and 512 samples. Assign PC FFT L/R to External Audio FFT Input and Windows L/R to Master.

The driver takes the place of the active ASIO device in Arena. Keep the application running. Desktop capture includes Arena, so avoid monitoring the inputs directly. Window capture follows a process tree and may include other windows of the same application. The local controls affect the display only. For removal, switch Arena back to Windows Audio, close the host, then click **Retirer ASIO**. Binaries are unsigned.

## Français

Sélectionne le PC entier ou une fenêtre pour faire réagir tes visuels au son. Le [guide de démarrage](LIRE-MOI.txt) explique le routage, la première activation et la désinstallation du pilote intégré.

## Build and test

On x64 Windows, install Visual Studio with Desktop development with C++ and a recent Windows 11 SDK. Run **build.cmd** to build the driver and embed it in PCFFT-2.exe. Run **PCFFT-2.exe --test** for local capture and FFT checks. Run **build\check.exe** from the project root for the driver test with PC FFT closed.

## License

Free and open source software under the [GNU General Public License](LICENSE), version 3 or later (GPL-3.0-or-later). You can use, study, share and change it. Versions you distribute must stay under the same license, with their source code. There is no warranty.

Independent project for Resolume Arena.
