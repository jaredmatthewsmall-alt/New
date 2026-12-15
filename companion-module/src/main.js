// Pillar module for Bitfocus Companion: Stream Deck buttons for Pillar, the worship presentation program.
// It connects to Pillar Remote (in Pillar: Remote ▸ Allow phones to control Pillar).
'use strict'

const { runEntrypoint } = require('@companion-module/base')
const { PillarInstance } = require('./instance')
const { upgradeScripts } = require('./upgrades')

runEntrypoint(PillarInstance, upgradeScripts)
