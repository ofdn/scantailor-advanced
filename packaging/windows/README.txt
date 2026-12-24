ScanTailor Advanced 1.2.1, OpenSpeaks beta 4
24 December 2026

This is a test version of ScanTailor Advanced, changed by Subhashish Panigrahi
for old printed books. It cleans book photos and scans, and makes pages ready
to read, print or share.


WHAT'S NEW IN THIS VERSION

- It finds the page in a book photo and leaves out colour charts and dark
  backgrounds.
- It removes coloured seals and pen marks.
- It reads old Odia print, and over 100 other languages, and makes a
  searchable PDF and a text file.
- It has a brush for erasing fingers and other marks.
- It removes spots, such as insect holes, stains and specks.
- It can use the same settings on every page.
- It adds text to PDFs you already have, a whole folder at a time.
- It saves a PDF without text.
- The page box now keeps the width and height you type.

It needs 64-bit Windows 10 (version 1809 or later) or Windows 11.


START

1. Right-click the zip file and choose Extract All.
2. Open the extracted folder and double-click scantailor-advanced.exe.
3. Windows may say "Windows protected your PC", because the program isn't
   signed. If you trust the person who sent it, click More info, then
   Run anyway.

Keep all the files together in one folder. Nothing is installed.


MAKE A BOOK

1. Click New Project and choose the folder with your page images
   (JPG, PNG or TIFF). To add text to a PDF, see "Add text to PDFs".
2. If it asks for the DPI, enter the DPI of your scans, such as 300 or 400.
3. Select step 5, Margins, and click the small arrow beside it. This runs
   steps 1 to 5 on all pages.
4. Look through the pages in step 4, and fix any box that is wrong.
5. Select step 6, Output, and click the small arrow beside it.
6. Your finished pages are in the folder named "out", next to your images.

Your original images aren't changed.


FIND THE PAGE (step 4, Select Content)

The orange box is the page and the blue box is the text. Page Box is set to
Auto and leaves out colour charts and dark backgrounds. If a box is wrong,
drag its edges.

To trim pages to a size:

1. Set Page Box to Manual.
2. Type the Width and Height, and press Enter. The box changes on the page.
   It can't be smaller than the blue text box.
3. To move the box, point between the orange and blue boxes, hold Shift
   and drag.
4. Click "Apply to ...", tick "Apply page box", choose All pages and click OK.
5. Run steps 5 and 6 again. The trimmed pages are in the "out" folder.


REMOVE SEALS AND PEN MARKS (step 6, Output)

Tick "Remove colored ink". It removes blue, purple, green and
bright red ink, and keeps the black print under it. Black or grey marks stay.


USE THE SAME SETTINGS ON EVERY PAGE (step 6, Output)

1. Tick "Use these settings on all pages" at the top of the left panel.
2. Change the settings on any page. Every page gets the same ones.
3. Click the small arrow beside step 6 to make all the pages again.

This replaces settings you chose for single pages. Erased marks stay.


REMOVE SPOTS (step 6, Output)

1. Set Mode to Black and White or Mixed.
2. Under Options in the left panel, tick "Remove spots".
3. Open the Despeckling tab to see what was removed.

Spots close to the text stay. Erase those by hand.


ERASE FINGERS AND OTHER MARKS (step 6, Output)

1. Click "Erase by hand" at the top of the left panel.
2. Paint over the mark. Pink shows what will be erased.
   The saved page gets the colour of the paper around it.
3. Press ] for a bigger brush and [ for a smaller one, or move the Size slider.
4. Click "Erase by hand" again to see the finished page.

Undo removes the last stroke. Undo all brings back the whole page.
Hold Shift and drag to move the page while you erase.


READ THE TEXT (OCR)

1. Run step 6, Output, for all pages.
2. Open Tools, then "Recognize text (OCR) ...".
3. Choose the language of the book, then the model.
4. Choose a name. You get a PDF you can search and a text file.

The app comes with ori_histv3, made for old Odia print. Other models are
downloaded once, from the Tesseract pages on GitHub:

- Best: most accurate, slower
- Fast: quicker, less accurate
- Standard: between best and fast
- Community: made by contributors, such as ori_hist for old Odia print

You can add your own model from a .traineddata file or a link.
Tick "Always use this model" if you don't want to be asked again. To change
it later, open Tools, then "OCR language and model ...".

The text file has the same lines as the page.
OCR makes mistakes, so check the text before you use it.


SAVE A PDF WITHOUT TEXT

1. Run step 6, Output, for all pages.
2. Open Tools, then "Save PDF without text ...".
3. Choose a name.


ADD TEXT TO PDFS

1. Put your scanned PDFs in one folder. Folders inside it are read too.
2. Open Tools, then "Add text to PDFs (OCR) ...".
3. Choose the folder with your PDFs, and a folder to save in.
4. Click Start.

The new PDFs have the same names and look the same. Each one has a text file
beside it. Your own PDFs aren't changed.

You can click Stop at any time. Click Start again later, and it leaves out
the books that are ready. PDFs that have text already are left out too.
The file ocr-report.csv lists every book, and why any of them failed.

Try ten books first. For many books, turn off sleep in Windows settings.


PLEASE TELL US

- the version: OpenSpeaks beta 4 (also under Help, About)
- your Windows version
- which step went wrong, and on which page
- the page image and a screenshot, if you can share them

Send this to the person who gave you the zip file.


CREDITS AND LICENCES

ScanTailor was first made by Joseph Artsimovich. ScanTailor Advanced was made
by 4lex4, and the ScanTailor-Advanced contributors look after it now. Its
other contributors are U235, Robert B., Andrey Bergman, Petr Kovář,
Vadim Kuznetsov, monday2000 and Alexander Trufanov.

The changes in the OpenSpeaks version are by Subhashish Panigrahi, 2026.

All of it is under the GNU GPL version 3 (LICENSE.txt). You can use, share
and change it under the same licence. The full source is in source.zip.

The ori_histv3 model was trained by Subhashish Panigrahi. The training used
text by Upendra Bhanja from Odia Virtual Academy, and scans from Ravenshaw
University and the British Library (EAP1616) and from Srujanika, including
the 1939 edition by Shekh Nazir Mohammad.

Reviewer: Nikhil Mohan Pattanaik (Srujanika).

It also uses Qt (GNU LGPL version 3), Tesseract OCR and its contributors'
work (Apache License 2.0), Leptonica by Dan Bloomberg, libjpeg-turbo,
libpng, libtiff, zlib and Boost.

PDFs are read with mutool from MuPDF 1.28.0 by Artifex Software (GNU AGPL
version 3, source at https://mupdf.com/releases). Text is added to them with
qpdf 12.4.4 by Jay Berkenbilt (Apache License 2.0, https://qpdf.org).
