#pragma once

/* <editor-fold desc="MIT License">

Copyright(c) 2024 Robert Osfield

Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated documentation files (the "Software"), to deal in the Software without restriction, including without limitation the rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to permit persons to whom the Software is furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.

</editor-fold> */

#include <vsg/nodes/MatrixTransform.h>
#include <vsg/io/Logger.h>

namespace vsg
{

    /// Joint transform node for specify skinning matrices transform matrices
    class VSG_DECLSPEC Joint : public Inherit<MatrixTransform, Joint>
    {
    public:
        Joint();
        Joint(const Joint& rhs, const CopyOp& copyop = {});

        unsigned int index = 0;
        std::string name;
        bool doRecordTraversal = false;

    public:
        ref_ptr<Object> clone(const CopyOp& copyop = {}) const override { return Joint::create(*this, copyop); }
        int compare(const Object& rhs) const override;

        void read(Input& input) override;
        void write(Output& output) const override;

        using MatrixTransform::traverse;

        void traverse(RecordTraversal& rt) const override
        {
            if (doRecordTraversal)
            {
                for (auto& child : children) child->accept(rt);
            }
        }

    protected:
        ~Joint() override;
    };
    VSG_type_name(vsg::Joint);

    /// Utiliy, used by loaders, that traverses the subgraph and set/unset the Joint::doRecordTraversal value based on whether it's subgraph contains Commands that will require being traversed by the RecordTraversal
    class VSG_DECLSPEC JointContainsRendering : public Inherit<Visitor, JointContainsRendering>
    {
    public:

        size_t renderableCount = 0;

        void apply(Node& node) override;
        void apply(Command& command) override;
        void apply(StateGroup& sg) override;
        void apply(Light& light) override;
        void apply(Joint& joint) override;
    };
    VSG_type_name(vsg::JointContainsRendering);

} // namespace vsg
