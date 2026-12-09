# REFLECTION:

## Where the agent was most reliable

The agent was strongest where the work was reading. It read the flash log dumps, the datasheets and the stream of data coming over the COM3 port faster and more accurately than I could. It understood error messages better than I did, and it saved me hours of searching for the right information. Its sprint planning and its debugging of the firmware were also solid. For example, it read the Dec 7 dump and recognised that "both sectors railed, then a new boot" meant power was collapsing, not that the sensors had failed. I would not have worked that out on my own. The agent was most useful as a fast reader and reviewer, with me writing the Pico firmware myself.

## Where it was least reliable against real hardware

The agent is software. It cannot see my bench, so it cannot know what is actually wrong with a board. I had to describe each problem in words and photos and run its suggestions on the hardware myself. It sounded sure about boards it had never seen. When it was guessing, it often gave a guess as a plan. The clearest case was the AD8317 backup module on Dec 3.

## One bug it introduced that I caught

The AD8317 module read 0 V on its output. The agent told me to solder a bridge on jumper J2 so the signal could reach Vout, and later said J2 "probably" linked Vset to Vout. It had said it was inferring that from the board's layout, not confirming it. I did not trust that and told it to research the board before I soldered anything else. The multimeter then showed the J2 bridge was tied to ground and the output stayed at 0 V on a second, new module too. The agent withdrew its claim, apologised, and guessed instead that my output wire was shorted to the SMA shell. I could not make the module work, so I dropped the backup and waited for the custom RF boards, which arrived on Dec 5.

## What changed in how I worked

After that, I stopped relying on the agent for facts I could not check. I made it go out and find sources, and I read them myself afterwards to judge whether they were credible. When its output was weak, I rewrote the prompt, because the quality depended on the topic and on how I asked. On hardware I sent it each measurement before asking for the next step. I also kept the firmware code for myself after the Nov 23 "undo everything" episode, because I have to be able to explain every line.

## What I would do differently

Nothing about how I used the agent. At the start of the semester I was uneasy about the ethics of AI built by very large technology companies. Being required to use Claude for this project did not change that. It made my view firmer.
