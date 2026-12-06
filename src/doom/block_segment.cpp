#include "block_segment.h"
#include "../bunny-sector-math.h"
#include "doom_render_util.h"
#include <mgdl.h>

const int BLOCK_SEGMENT_AMOUNT = 64;
static BlockSegment blockSegments[BLOCK_SEGMENT_AMOUNT];
static BlockSegment allBlockSegments[BLOCK_SEGMENT_AMOUNT];
static int lastBlockSegment = 0;
static int allSegmentCount = 0;
static int MAX_16 = 0x7FFF;


BlockSegment::BlockSegment()
{
	start = 0;
	end = 0;
	nextIndex = -1;
	prevIndex = -1;
	myIndex = -1;
	isPortal = false;
}

BlockSegment::BlockSegment(int left, int right, int prev, int next, int index, bool portal, int middleHeight)
{
	start = left;
	end = right;
	prevIndex = prev;
	nextIndex = next;
	myIndex = index;
	isPortal = portal;
	this->middleHeight = middleHeight;
}

bool BlockSegment::OverlapsWith(BlockSegment& other)
{

	// Overlap:  Determine whether the two number ranges overlap.
	// #define Overlap(a0,a1,b0,b1) (map_min(a0,a1) <= map_max(b0,b1) && map_min(b0,b1) <= map_max(a0,a1))

	if (MinI(start, end) <= MaxI(other.start, other.end) && MinI(other.start, other.end) <= MaxI(start, end))
	{
		return true;
	}
	return false;

}

void BlockSegment::MergeInto(BlockSegment& other)
{
	if (start >= other.start && end <= other.end)
	{
		// This is inside the other!
	}
	if (start < other.start)
	{
		other.start = start;
	}
	if (end > other.end)
	{
		other.end = end;
	}
}

	void BlockSegment::Drop()
	{
		if (prevIndex >= 0)
		{
			BlockSegment& prevSegment = blockSegments[prevIndex];
			prevSegment.nextIndex = nextIndex;
		}
		if (nextIndex >= 0)
		{
			BlockSegment& nextSegment = blockSegments[nextIndex];
			nextSegment.prevIndex = prevIndex;
		}
	}


void ResetBlockSegments()
{
	blockSegments[0] = BlockSegment(-MAX_16, -SCREEN_WIDTH/2, -1, 1, 0, false, 0);
	blockSegments[1] = BlockSegment(SCREEN_WIDTH/2, MAX_16, 0, -1, 1, false, 0);
	lastBlockSegment = 2;
	allSegmentCount = 0;
}

bool IsScreenBlocked()
{
	if (blockSegments[0].start <= -MAX_16 + 1 && blockSegments[0].end >= MAX_16-1)
	{
		//printf(">>>>>>>>>>  Screen blocked\n");
		return true;
	}
	return false;
}

bool IsSegmentBlocked(int startx, int endx)
{
	int nextIndex = 0;
	while(nextIndex >= 0)
	{
		BlockSegment& seg = blockSegments[nextIndex];
		if (startx >= seg.start && endx <= seg.end)
		{
			return true;
		}
		nextIndex = seg.nextIndex;
	}
	return false;
}

void PushBlockSegment(int startx, int endx, bool isPortal, int middleHeight)
{
	//printf("Push segment %d -> %d\n", startx, endx);
	BlockSegment& drawn = blockSegments[lastBlockSegment];
	drawn.start = startx;
	drawn.end = endx;
	drawn.isPortal = isPortal;
	allBlockSegments[allSegmentCount].start = startx;
	allBlockSegments[allSegmentCount].end = endx;
	allBlockSegments[allSegmentCount].isPortal = isPortal;
	allBlockSegments[allSegmentCount].middleHeight = middleHeight;
	if (allSegmentCount < BLOCK_SEGMENT_AMOUNT)
	{
		allSegmentCount += 1;
	}
	InsertNewSegment(drawn);
}

void InsertNewSegment(BlockSegment& drawn)
{
	bool merged = false;

	// Remember what was the previous target
	int previousTargetIndex = -1;

	// Start with targeting the first
	int targetIndex = 0;
	while(targetIndex >= 0 && targetIndex < BLOCK_SEGMENT_AMOUNT)
	{
		BlockSegment& target = blockSegments[targetIndex];

		// 1. Try merge
		if (drawn.OverlapsWith(target))
		{
			drawn.MergeInto(target);
			merged = true;
			break;
		} // 2. Insert?
		else if (drawn.end < target.start)
		{
			// Get my index in list
			drawn.myIndex = lastBlockSegment;
			// Set the previous target as my previous segment
			drawn.prevIndex = previousTargetIndex;

			// If the previous one was not -1
			if (previousTargetIndex >= 0)
			{
				BlockSegment& previous = blockSegments[previousTargetIndex];
				// Make me the next one of previous target
				previous.nextIndex = drawn.myIndex;
			}
			BlockSegment& next = blockSegments[targetIndex];
			// Make me the previous of the target
			next.prevIndex = drawn.myIndex;
			// Make target my next segment
			drawn.nextIndex = targetIndex;

			blockSegments[lastBlockSegment] = drawn;
			if (lastBlockSegment + 1< BLOCK_SEGMENT_AMOUNT)
			{
				lastBlockSegment += 1;
				break; // NOTE Done with this block
			}
			else
			{
				// BUG!
			printf("Too many but why\n");
				break;
			}
		}
		// 3. Try next one
		else if (drawn.start > target.end)
		{
			previousTargetIndex = targetIndex;
			// Take the index of the next segment
			targetIndex = target.nextIndex;
			//
			if (targetIndex < 0)
			{
				// This was the last one
				break;
			}
			continue;
		}
	}


	if (merged)
	{
		BlockSegment& target = blockSegments[targetIndex];
		int nextIndex = target.nextIndex;
		// See if touches the next one
		while (nextIndex >= 0)
		{
			// 4. Check if merge reaches next one
			BlockSegment& nextSegment = blockSegments[nextIndex];
			if (target.OverlapsWith(nextSegment))
			{
				nextSegment.MergeInto(target);
				// 5.
				nextSegment.Drop();
				nextIndex = nextSegment.nextIndex;
			}
			else
			{
				break;
			}
		}
	}
}

color32 GetDebugColor(int index)
{
	index = index % 16;
	switch(index)
	{
		case 0: return Debug_Black;
		case 1: return Debug_Red;
		case 2: return Debug_Green;
		case 3: return Debug_Blue;
		case 4: return Debug_Cyan;
		case 5: return Debug_Magenta;
		case 6: return Debug_Yellow;
		case 7: return Debug_White;

		case 8: return Debug_Gray;
		case 9: return Debug_LightRed;
		case 10: return Debug_LightGreen;
		case 11: return Debug_LightBlue;
		case 12: return Debug_LightCyan;
		case 13: return Debug_LightMagenta;
		case 14: return Debug_LightYellow;
		case 15: return Debug_LightGray;
	}
	return Debug_White;
}
void DrawBlockSegmentDebug(Menu* menu)
{
	for (int i = 0; i < allSegmentCount; i++)
	{
		BlockSegment seg = allBlockSegments[i];
		if (seg.isPortal)
		{
			Menu_TextF(menu, "X%dX",  seg.middleHeight);

		}
		else
		{
			Menu_TextF(menu, "[%d,%d]", seg.start, seg.end);
		}
	}
	glPushMatrix();
	glTranslatef(mgdl_GetScreenWidth()/2, mgdl_GetScreenHeight()/2, 0.0f);
			glBegin(GL_LINE_LOOP);
			mgdl_glColor32(Debug_Cyan);
			glVertex2f(-100, 0);
			glVertex2f(100, 0);
			mgdl_glColor32(Debug_Magenta);
			glVertex2f(100, 100);
			glVertex2f(-100, 100);

			glEnd();
	for (int i = 0; i < allSegmentCount; i++)
	{
		color32 sc = GetDebugColor(i + 1);
		BlockSegment seg = allBlockSegments[i];
		float x= seg.start;
		float y= mgdl_GetScreenHeight()/2-i*8;
		float w = seg.end-seg.start;
		float h = 8;
		if (seg.isPortal)
		{
			glBegin(GL_LINE_LOOP);
			mgdl_glColor32(sc);
			glVertex2f(x, y);
			glVertex2f(x+w, y);
			glVertex2f(x, y-seg.middleHeight);
			glVertex2f(x+w, y-seg.middleHeight);

			glEnd();
		}
		else
		{
			glBegin(GL_LINE_LOOP);
				mgdl_glColor32(Debug_Cyan);
				glVertex2f(x, y);
				glVertex2f(x+w, y);
				mgdl_glColor32(Debug_Magenta);
				glVertex2f(x+w, y-h);
				glVertex2f(x, y-h);
			glEnd();
		}
	}
	glPopMatrix();
}
