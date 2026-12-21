'use strict';
/*
 * PF-DIST-M02 download activation state.
 *
 * State A (pending) is the default. Keep this object unchanged until the owner
 * approvals and anonymous asset verification in PUBLICATION-EXECUTION.md are
 * complete. State B is verified locally with the fixture in website-review;
 * after publication, replace this file with the approved available state.
 */
window.PIXELFORGE_DOWNLOAD_STATE = Object.freeze({ state: 'pending' });
