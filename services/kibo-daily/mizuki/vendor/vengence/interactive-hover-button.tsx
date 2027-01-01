import { ArrowRight } from "lucide-react"

import { cn } from "../miyuki/lib/utils"

export function InteractiveHoverButton({
  children,
  className,
  ...props
}: React.ButtonHTMLAttributes<HTMLButtonElement>) {
  return (
    <button
      className={cn(
        "group bg-card relative w-auto cursor-pointer overflow-hidden rounded-full border p-2 px-6 text-center font-semibold",
        className
      )}
      {...props}
    >
      <div className="flex items-center gap-2">
        <div className="bg-[var(--primary)] h-2 w-2 rounded-full motion-safe:transition-all duration-300 motion-safe:group-hover:scale-[100.8]"></div>
        <span className="inline-block motion-safe:transition-all duration-300 motion-safe:group-hover:translate-x-12 motion-safe:group-hover:opacity-0">
          {children}
        </span>
      </div>
      <div aria-hidden="true" className="text-[var(--deep-text)] absolute inset-0 z-10 flex h-full w-full translate-x-12 items-center justify-center gap-2 opacity-0 motion-safe:transition-all duration-300 motion-safe:group-hover:translate-x-0 motion-safe:group-hover:opacity-100">
        <span>{children}</span>
        <ArrowRight />
      </div>
    </button>
  )
}
