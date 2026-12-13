// electron-builder afterPack hook.
// Without an Apple Developer ID the app is left unsigned, and Apple Silicon Macs refuse
// to run unsigned code ("PulpitShow is damaged"). Ad-hoc signing fixes that for free;
// the first launch then only needs right-click ▸ Open (see README).
const { execFileSync } = require('child_process');
const path = require('path');

exports.default = async function (context) {
  if (context.electronPlatformName !== 'darwin' || process.platform !== 'darwin') return;
  // In a universal build the per-arch temp copies are merged afterwards; sign only the result
  if (/-temp$/.test(context.appOutDir)) return;
  const app = path.join(context.appOutDir, `${context.packager.appInfo.productFilename}.app`);
  console.log(`  • ad-hoc signing ${app}`);
  execFileSync('codesign', ['--force', '--deep', '--sign', '-', app], { stdio: 'inherit' });
  execFileSync('codesign', ['--verify', '--deep', '--strict', app], { stdio: 'inherit' });
};
