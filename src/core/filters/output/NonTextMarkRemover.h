// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#ifndef SCANTAILOR_OUTPUT_NONTEXTMARKREMOVER_H_
#define SCANTAILOR_OUTPUT_NONTEXTMARKREMOVER_H_

class Dpi;

namespace imageproc {
class BinaryImage;
}

namespace output {
/**
 * Erases marks that stand apart from the text, such as holes, stains and specks.
 * Marks close to a word stay, because they could be a part of a letter or
 * punctuation. Lines, frames and pictures stay too.
 */
void removeNonTextMarks(imageproc::BinaryImage& image, const Dpi& dpi);
}  // namespace output
#endif  // ifndef SCANTAILOR_OUTPUT_NONTEXTMARKREMOVER_H_
