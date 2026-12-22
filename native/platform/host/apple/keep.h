/* keep.h: what is kept beyond a call is retained by hand unless the compiler does it (ARC). */
#ifndef DKR_KEEP_H
#define DKR_KEEP_H

#if __has_feature(objc_arc)
#define KEEP(o) (o)
#define DROP(o) ((void)(o))
#else
#define KEEP(o) [(o) retain]
#define DROP(o) [(o) release]
#endif

#endif
