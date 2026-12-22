// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#ifndef SCANTAILOR_OUTPUT_COLOREDINKREMOVER_H_
#define SCANTAILOR_OUTPUT_COLOREDINKREMOVER_H_

class QImage;

namespace output {
/**
 * Paints blue, purple, green and bright red ink over with the paper colour around it.
 * Black print stays, also where a seal crosses it. The image must be black on white.
 */
QImage removeColoredInk(const QImage& image);
}  // namespace output
#endif  // ifndef SCANTAILOR_OUTPUT_COLOREDINKREMOVER_H_
