// Windows: desktop and Start menu shortcuts for Pillar (offered on first run and in the File menu).
#pragma once

class QWidget;

// Creates the shortcuts and says how it went
void pillarCreateShortcuts(QWidget *parent);
// First run on Windows: ask once whether to create them
void pillarOfferShortcuts(QWidget *parent);
