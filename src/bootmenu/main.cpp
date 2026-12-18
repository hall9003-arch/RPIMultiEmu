//
// main.cpp - Entry point for the RPIMultiEmu Boot Menu kernel (Pi 5).
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with this program.  If not, see <https://www.gnu.org/licenses/>.
//

#include "bootmenu.h"
#include <circle/startup.h>

int main(void) {
  static CBootMenuKernel Kernel;
  if (!Kernel.Initialize()) {
    halt();
    return EXIT_HALT;
  }

  TBootMenuShutdown mode = Kernel.Run();
  if (mode == BootShutdownReboot) {
    reboot();
    return EXIT_REBOOT;
  }
  halt();
  return EXIT_HALT;
}
