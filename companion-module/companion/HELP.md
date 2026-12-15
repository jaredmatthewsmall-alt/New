## Pillar

Buttons for [Pillar](https://github.com/jaredmatthewsmall-alt/pillar), the worship presentation program: slides, song groups, playlists, Clear, Black and Logo, macros, timers, stage messages and screens. Buttons can show the live slide's words, the next slide, timers and macro names, coloured like Pillar's groups.

### Setting up

1. In Pillar, click **Remote** in the toolbar and tick **Allow phones to control Pillar**. (Or File ▸ Companion and Stream Deck ▸ Turn on Pillar Remote.)
2. Add this connection, and enter the **address**, **port** (1789 unless you changed it) and **PIN** that Pillar shows. Use `127.0.0.1` when Pillar runs on the same computer as Companion.
3. Drag buttons from **Presets** onto your Stream Deck.

If Pillar is on another computer, allow Pillar through its firewall on **Private networks**. Five wrong PINs lock Companion out for a minute.

### Actions

- **Next / Previous / First / Last slide**, **Go to slide** (a number, or a variable)
- **Go to group**: the first slide of Chorus, Verse 2, Bridge … in what is open (and its 2nd or 3rd time)
- **Clear all**, **Clear media**, **Clear slide words**, **Black screen**, **Logo** (toggle, on or off)
- **Open playlist item** (by number), **Next / Previous playlist item**, **Choose playlist**, **Open song**
- **Run macro** (by name or by its place in the Macros panel): Pillar's macros can change stage layouts, timers, QLC+ lights and Companion buttons
- **Timer** (start, stop, reset, show on stage), **Show / Hide stage message**, **Stage display layout**
- **Screens on or off** (audience or stage), **Video: play/pause or restart**
- **Show Bible passage** (for example `John 3:16`)

### Feedbacks

Black, Logo, Clear text and media live; a slide, group or playlist item is live; a timer is running, over time or on stage; stage message showing; screens on; connected to Pillar. **Slide group colour**, **Group colour** and **Macro colour** colour a button as Pillar does.

### Variables

`title`, `slide_number`, `slide_count`, `slide_text`, `slide_group`, `slide_tag`, `slide_notes`, `next_slide_text`, `next_slide_group`, `live_label`, `playlist`, `item`, `item_number`, `item_count`, `next_item`, `media`, `black`, `logo`, `clear`, `audience`, `stage`, `message`, `message_on`, `stage_timer`, `stage_timer_name`, `version`; `slide_1_text` … `slide_32_text` and `slide_N_group`; `timer_N_name`, `timer_N_time`; `macro_N_name`.

### The other way round

Pillar's macros can press Companion buttons too (File ▸ Companion and Stream Deck in Pillar), so a slide can switch cameras or change the lights through Companion. Turn on **Settings ▸ Protocols ▸ HTTP Remote Control** in Companion for that.
